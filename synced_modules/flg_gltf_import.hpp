#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <fstream>
#include <vector>
#include <string>
#include <functional>
#include <memory>
#include <limits>
#include <json/json.h>
#include "flg_mesh.hpp"

namespace FLGGLTF {

using Mat = double[16];

inline void identity(Mat m) {
    for(int i=0;i<16;i++) m[i]=(i%5==0)?1.0:0.0;
}

inline void multiply(const Mat a,const Mat b,Mat o) {
    Mat t{};
    for(int r=0;r<4;r++)
      for(int c=0;c<4;c++)
        for(int k=0;k<4;k++)
          t[r*4+c]+=a[r*4+k]*b[k*4+c];
    std::memcpy(o,t,sizeof(t));
}

inline void localTransform(const Json::Value& n,Mat m) {
    identity(m);

    if(n["matrix"].isArray() && n["matrix"].size()==16) {
        for(int r=0;r<4;r++)
          for(int c=0;c<4;c++)
            m[r*4+c]=n["matrix"][c*4+r].asDouble();
        return;
    }

    double t[3]={0,0,0},s[3]={1,1,1};
    double q[4]={0,0,0,1};

    if(n["translation"].size()==3)
      for(int i=0;i<3;i++) t[i]=n["translation"][i].asDouble();

    if(n["scale"].size()==3)
      for(int i=0;i<3;i++) s[i]=n["scale"][i].asDouble();

    if(n["rotation"].size()==4)
      for(int i=0;i<4;i++) q[i]=n["rotation"][i].asDouble();

    double x=q[0],y=q[1],z=q[2],w=q[3];

    m[0]=(1-2*(y*y+z*z))*s[0];
    m[1]=(2*(x*y-z*w))*s[1];
    m[2]=(2*(x*z+y*w))*s[2];

    m[4]=(2*(x*y+z*w))*s[0];
    m[5]=(1-2*(x*x+z*z))*s[1];
    m[6]=(2*(y*z-x*w))*s[2];

    m[8]=(2*(x*z-y*w))*s[0];
    m[9]=(2*(y*z+x*w))*s[1];
    m[10]=(1-2*(x*x+y*y))*s[2];

    m[3]=t[0]; m[7]=t[1]; m[11]=t[2];
}

inline void point(const Mat m,float& x,float& y,float& z) {
    float a=float(m[0]*x+m[1]*y+m[2]*z+m[3]);
    float b=float(m[4]*x+m[5]*y+m[6]*z+m[7]);
    float c=float(m[8]*x+m[9]*y+m[10]*z+m[11]);
    x=a; y=b; z=c;
}

inline void normal(const Mat m,float& x,float& y,float& z) {
    double a=m[0],b=m[1],c=m[2];
    double d=m[4],e=m[5],f=m[6];
    double g=m[8],h=m[9],i=m[10];

    double det=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if(std::abs(det)<1e-12) return;

    double nx=((e*i-f*h)*x+(f*g-d*i)*y+(d*h-e*g)*z)/det;
    double ny=((c*h-b*i)*x+(a*i-c*g)*y+(b*g-a*h)*z)/det;
    double nz=((b*f-c*e)*x+(c*d-a*f)*y+(a*e-b*d)*z)/det;

    double len=std::sqrt(nx*nx+ny*ny+nz*nz);
    if(len>1e-12) {
        x=float(nx/len); y=float(ny/len); z=float(nz/len);
    }
}

struct Reader {
    const Json::Value& root;
    const std::vector<unsigned char>& bin;

    bool layout(int id,size_t& start,size_t& stride,
                size_t& count,int& component,int& elements) const {
        const auto& ac=root["accessors"];
        const auto& views=root["bufferViews"];

        if(!ac.isArray() || id<0 || id>=int(ac.size())) return false;
        const auto& a=ac[id];

        if(!a.isMember("bufferView") || a.isMember("sparse")) return false;

        int vi=a["bufferView"].asInt();
        if(vi<0 || vi>=int(views.size())) return false;

        const auto& v=views[vi];
        if(v.get("buffer",0).asInt()!=0) return false;

        component=a["componentType"].asInt();
        count=size_t(a["count"].asUInt64());

        size_t width=0;
        if(component==5126 || component==5125) width=4;
        else if(component==5123) width=2;
        else if(component==5121) width=1;
        else return false;

        std::string type=a["type"].asString();
        if(type=="SCALAR") elements=1;
        else if(type=="VEC2") elements=2;
        else if(type=="VEC3") elements=3;
        else if(type=="VEC4") elements=4;
        else return false;

        size_t elementBytes=width*size_t(elements);
        size_t viewOffset=size_t(v.get("byteOffset",0).asUInt64());
        size_t viewLength=size_t(v["byteLength"].asUInt64());
        size_t accessorOffset=size_t(a.get("byteOffset",0).asUInt64());

        stride=v.isMember("byteStride")
            ? size_t(v["byteStride"].asUInt64()) : elementBytes;

        if(stride<elementBytes || accessorOffset>viewLength) return false;

        if(count>0) {
            if(count-1>(std::numeric_limits<size_t>::max()-elementBytes)/stride)
                return false;
            size_t required=(count-1)*stride+elementBytes;
            if(required>viewLength-accessorOffset) return false;
        }

        if(viewOffset>bin.size() || accessorOffset>bin.size()-viewOffset)
            return false;

        start=viewOffset+accessorOffset;

        if(count>0) {
            size_t required=(count-1)*stride+elementBytes;
            if(required>bin.size()-start) return false;
        }

        return true;
    }

    bool vec3(int id,std::vector<float>& out) const {
        size_t start,stride,count;
        int component,elements;

        if(!layout(id,start,stride,count,component,elements) ||
           component!=5126 || elements!=3 || count>1000000)
            return false;

        out.resize(count*3);
        for(size_t i=0;i<count;i++) {
            std::memcpy(&out[i*3],bin.data()+start+i*stride,12);
            for(int j=0;j<3;j++)
                if(!std::isfinite(out[i*3+j])) return false;
        }
        return true;
    }

    bool indices(int id,std::vector<uint32_t>& out) const {
        size_t start,stride,count;
        int component,elements;

        if(!layout(id,start,stride,count,component,elements) ||
           elements!=1 || count>3000000 ||
           (component!=5121 && component!=5123 && component!=5125))
            return false;

        out.resize(count);
        for(size_t i=0;i<count;i++) {
            const unsigned char* p=bin.data()+start+i*stride;
            if(component==5121) out[i]=p[0];
            else if(component==5123) {
                uint16_t v;
                std::memcpy(&v,p,2);
                out[i]=v;
            } else {
                std::memcpy(&out[i],p,4);
            }
        }
        return true;
    }
};

inline bool load(const char* path,Mesh& result,std::string& error) {
    std::ifstream f(path,std::ios::binary);
    if(!f) { error="Cannot open GLB"; return false; }

    f.seekg(0,std::ios::end);
    auto fileSize=f.tellg();

    if(fileSize<20 || fileSize>256*1024*1024) {
        error="Invalid GLB file size"; return false;
    }

    f.seekg(0);
    std::vector<unsigned char> file(static_cast<size_t>(fileSize));
    f.read(reinterpret_cast<char*>(file.data()),file.size());
    if(!f) { error="GLB read failed"; return false; }

    auto u32=[&](size_t p)->uint32_t {
        uint32_t v;
        std::memcpy(&v,file.data()+p,4);
        return v;
    };

    if(u32(0)!=0x46546C67 || u32(4)!=2 ||
       u32(8)!=file.size()) {
        error="Invalid GLB header"; return false;
    }

    size_t p=12;
    std::string jsonText;
    std::vector<unsigned char> bin;

    while(p+8<=file.size()) {
        uint32_t len=u32(p),type=u32(p+4);
        p+=8;

        if(len>file.size()-p) {
            error="GLB chunk exceeds file bounds"; return false;
        }

        if(type==0x4E4F534A)
            jsonText.assign(reinterpret_cast<char*>(file.data()+p),len);
        else if(type==0x004E4942)
            bin.assign(file.begin()+p,file.begin()+p+len);

        p+=len;
    }

    if(jsonText.empty() || bin.empty()) {
        error="Missing GLB JSON or BIN chunk"; return false;
    }

    Json::CharReaderBuilder builder;
    Json::Value root;
    std::string parseErrors;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());

    if(!reader->parse(jsonText.data(),
                      jsonText.data()+jsonText.size(),
                      &root,&parseErrors)) {
        error="JSON parse failed: "+parseErrors;
        return false;
    }

    if(root["buffers"].empty() ||
       root["buffers"][0]["byteLength"].asUInt64()>bin.size()) {
        error="GLB buffer length mismatch"; return false;
    }

    Reader rd{root,bin};
    const auto& nodes=root["nodes"];
    const auto& meshes=root["meshes"];

    if(!nodes.isArray() || !meshes.isArray()) {
        error="GLB nodes or meshes missing"; return false;
    }

    int scene=root.get("scene",0).asInt();
    if(!root["scenes"].isArray() ||
       scene<0 || scene>=int(root["scenes"].size())) {
        error="Invalid active scene"; return false;
    }

    size_t baseVertex=result.v.size();
    size_t baseIndex=result.i.size();
    std::vector<bool> active(nodes.size(),false);

    std::function<bool(int,const Mat&,int)> visit;
    visit=[&](int ni,const Mat& parent,int depth)->bool {
        if(depth>128 || ni<0 || ni>=int(nodes.size())) {
            error="Invalid node tree"; return false;
        }
        if(active[ni]) {
            error="Node hierarchy cycle"; return false;
        }

        active[ni]=true;
        const auto& node=nodes[ni];

        Mat local,world;
        localTransform(node,local);
        multiply(parent,local,world);

        if(node.isMember("mesh")) {
            int mi=node["mesh"].asInt();
            if(mi<0 || mi>=int(meshes.size())) {
                error="Invalid mesh reference"; return false;
            }

            const auto& primitives=meshes[mi]["primitives"];
            for(const auto& primitive:primitives) {
                if(primitive.get("mode",4).asInt()!=4) {
                    error="Only triangle primitives supported"; return false;
                }

                const auto& attrs=primitive["attributes"];
                if(!attrs.isMember("POSITION")) {
                    error="Missing POSITION attribute"; return false;
                }

                std::vector<float> positions,normals;
                if(!rd.vec3(attrs["POSITION"].asInt(),positions)) {
                    error="Invalid POSITION accessor"; return false;
                }

                bool hasNormals=attrs.isMember("NORMAL");
                if(hasNormals &&
                   !rd.vec3(attrs["NORMAL"].asInt(),normals)) {
                    error="Invalid NORMAL accessor"; return false;
                }

                if(hasNormals && normals.size()!=positions.size()) {
                    error="NORMAL count mismatch"; return false;
                }

                size_t count=positions.size()/3;
                if(count==0 || count>1000000 ||
                   result.v.size()+count>2000000) {
                    error="Vertex limit exceeded"; return false;
                }

                float color[3]={1,1,1};
                int material=primitive.get("material",-1).asInt();

                if(material>=0) {
                    if(material>=int(root["materials"].size())) {
                        error="Invalid material reference"; return false;
                    }

                    const auto& factor=root["materials"][material]
                        ["pbrMetallicRoughness"]["baseColorFactor"];

                    if(factor.isArray() && factor.size()>=3)
                        for(int k=0;k<3;k++)
                            color[k]=float(factor[k].asDouble());
                }

                uint32_t vertexBase=uint32_t(result.v.size());

                for(size_t k=0;k<count;k++) {
                    float x=positions[k*3];
                    float y=positions[k*3+1];
                    float z=positions[k*3+2];

                    float nx=0,ny=1,nz=0;
                    if(hasNormals) {
                        nx=normals[k*3];
                        ny=normals[k*3+1];
                        nz=normals[k*3+2];
                    }

                    point(world,x,y,z);
                    normal(world,nx,ny,nz);

                    result.v.push_back({
                        x,y,z,nx,ny,nz,
                        color[0],color[1],color[2]
                    });
                }

                std::vector<uint32_t> idx;

                if(primitive.isMember("indices")) {
                    if(!rd.indices(primitive["indices"].asInt(),idx)) {
                        error="Invalid index accessor"; return false;
                    }
                } else {
                    idx.resize(count);
                    for(size_t k=0;k<count;k++) idx[k]=uint32_t(k);
                }

                if(idx.empty() || idx.size()%3!=0 ||
                   result.i.size()+idx.size()>6000000) {
                    error="Invalid triangle index count"; return false;
                }

                for(uint32_t v:idx) {
                    if(v>=count) {
                        error="Index exceeds vertex count"; return false;
                    }
                    result.i.push_back(vertexBase+v);
                }
            }
        }

        if(node["children"].isArray()) {
            for(const auto& child:node["children"]) {
                if(!visit(child.asInt(),world,depth+1)) return false;
            }
        }

        active[ni]=false;
        return true;
    };

    Mat rootTransform;
    identity(rootTransform);

    const auto& sceneNodes=root["scenes"][scene]["nodes"];
    if(!sceneNodes.isArray()) {
        error="Scene has no root nodes"; return false;
    }

    for(const auto& n:sceneNodes) {
        if(!visit(n.asInt(),rootTransform,0)) return false;
    }

    if(result.v.size()==baseVertex || result.i.size()==baseIndex) {
        error="Scene produced no indexed geometry"; return false;
    }

    return true;
}

}
