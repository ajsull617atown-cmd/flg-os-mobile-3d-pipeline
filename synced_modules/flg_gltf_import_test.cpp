#include <cstdint>
#include <iostream>
#include <string>
#include "flg_gltf_import.hpp"

int main(int argc,char** argv) {
    if(argc<2) {
        std::cerr<<"Usage: flg_gltf_import_test file.glb\n";
        return 2;
    }

    Mesh mesh;
    std::string error;

    std::cout<<"FLG BUILD24 GLB IMPORT TEST\n";
    std::cout<<"Input: "<<argv[1]<<"\n";

    if(!FLGGLTF::load(argv[1],mesh,error)) {
        std::cerr<<"GLB_IMPORT: FAIL\n"<<error<<"\n";
        return 1;
    }

    std::cout<<"GLB_IMPORT: PASS\n";
    std::cout<<"VERTICES: "<<mesh.v.size()<<"\n";
    std::cout<<"INDICES: "<<mesh.i.size()<<"\n";
    std::cout<<"TRIANGLES: "<<mesh.i.size()/3<<"\n";

    if(mesh.v.empty() || mesh.i.empty()) return 1;

    float minX=mesh.v[0].px,maxX=minX;
    float minY=mesh.v[0].py,maxY=minY;
    float minZ=mesh.v[0].pz,maxZ=minZ;

    for(const auto& v:mesh.v) {
        minX=std::min(minX,v.px); maxX=std::max(maxX,v.px);
        minY=std::min(minY,v.py); maxY=std::max(maxY,v.py);
        minZ=std::min(minZ,v.pz); maxZ=std::max(maxZ,v.pz);
    }

    std::cout<<"BOUNDS X: "<<minX<<" .. "<<maxX<<"\n";
    std::cout<<"BOUNDS Y: "<<minY<<" .. "<<maxY<<"\n";
    std::cout<<"BOUNDS Z: "<<minZ<<" .. "<<maxZ<<"\n";
    std::cout<<"MATERIAL COLOR SAMPLE: "
             <<mesh.v[0].r<<","
             <<mesh.v[0].g<<","
             <<mesh.v[0].b<<"\n";
    std::cout<<"BUILD24_IMPORT_TEST: PASS\n";
    return 0;
}
