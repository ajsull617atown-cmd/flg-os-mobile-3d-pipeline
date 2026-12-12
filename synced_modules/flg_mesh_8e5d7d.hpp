#pragma once
#include <vector>
#include <glm/glm.hpp>
struct Vertex{glm::vec4 pos; glm::vec4 color; glm::vec4 normal;}; // pos.w = type
enum MeshType{CUBE=0,PLANE=1,SPHERE=2,CYLINDER=3,TORUS=4,OBJ=5};

inline std::vector<Vertex> GenCube(glm::vec3 center, glm::vec3 size, glm::vec4 col, float type){
  std::vector<Vertex> v; glm::vec3 hs=size*0.5f;
  glm::vec3 pts[8]={{-hs.x+center.x,-hs.y+center.y,-hs.z+center.z},{hs.x+center.x,-hs.y+center.y,-hs.z+center.z},{hs.x+center.x,hs.y+center.y,-hs.z+center.z},{-hs.x+center.x,hs.y+center.y,-hs.z+center.z},{-hs.x+center.x,-hs.y+center.y,hs.z+center.z},{hs.x+center.x,-hs.y+center.y,hs.z+center.z},{hs.x+center.x,hs.y+center.y,hs.z+center.z},{-hs.x+center.x,hs.y+center.y,hs.z+center.z}};
  int idx[36]={0,1,2,0,2,3,4,6,5,4,7,6,0,4,5,0,5,1,2,5,6,2,1,5,3,2,6,3,6,7,0,3,7,0,7,4};
  for(int i=0;i<36;i++){Vertex vert; vert.pos=glm::vec4(pts[idx[i]],type); vert.color=col; vert.normal=glm::vec4(0,0,1,0); v.push_back(vert);}
  return v;
}
inline std::vector<Vertex> GenTorusPartial(glm::vec3 center, float R, float r, int segR, int segr, float arcDeg, glm::vec4 col){
  std::vector<Vertex> v; float arc=arcDeg*3.14159f/180.f;
  for(int i=0;i<segR;i++){ float u0=float(i)/segR*arc, u1=float(i+1)/segR*arc;
  for(int j=0;j<segr;j++){ float v0=float(j)/segr*6.28318f, v1=float(j+1)/segr*6.28318f;
    auto p=[&](float u,float vv){float x=(R+r*cos(vv))*cos(u)+center.x; float y=(R+r*cos(vv))*sin(u)+center.y; float z=r*sin(vv)+center.z; return glm::vec3(x,y,z);};
    glm::vec3 p00=p(u0,v0),p01=p(u0,v1),p10=p(u1,v0),p11=p(u1,v1);
    Vertex a{glm::vec4(p00,4),col,{}},b{glm::vec4(p01,4),col,{}},c{glm::vec4(p10,4),col,{}},d{glm::vec4(p11,4),col,{}};
    v.insert(v.end(),{a,b,c, b,d,c});
  }} return v;
}
inline std::vector<Vertex> GenFLG_OS(){
  std::vector<Vertex> out; auto add=[&](auto vv){out.insert(out.end(),vv.begin(),vv.end());};
  glm::vec4 orange(0.96,0.55,0.28,1), gray(0.4,0.4,0.45,1);
  // F at x=-0.7 - vertical + top + mid, extruded depth 0.15
  add(GenCube({-0.7,0,0.05},{0.15,0.8,0.15},orange,0));
  add(GenCube({-0.55,0.3,0.05},{0.35,0.12,0.15},orange,0));
  add(GenCube({-0.55,0.0,0.05},{0.28,0.12,0.15},orange,0));
  // L at x=0
  add(GenCube({0,0,0.05},{0.15,0.8,0.15},orange,0));
  add(GenCube({0.15, -0.34,0.05},{0.4,0.12,0.15},orange,0));
  // G at x=0.7 = real C torus 300deg + inner bar - NO FAKE HOLE
  add(GenTorusPartial({0.7,0,0.05},0.32,0.07,36,16,300,orange)); // type=4, 300deg open
  add(GenCube({0.7, -0.15,0.05},{0.08,0.18,0.12},gray,0)); // G notch bar
  add(GenCube({0.85, -0.1,0.05},{0.18,0.08,0.12},gray,0));
  return out;
}
