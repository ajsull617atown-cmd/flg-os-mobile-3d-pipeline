#pragma once
#include <vector>
#include <array>
#include <fstream>
#include <sstream>
#include <cmath>
struct Vertex { float px,py,pz; float nx,ny,nz; float r,g,b; };
struct Mesh { std::vector<Vertex> v; std::vector<uint32_t> i; };

inline Mesh GenCube(){
 Mesh m;
 float s=0.5f;
 struct {float x,y,z,nx,ny,nz;} c[36]={
 {-s,-s,-s,0,0,-1},{ s,-s,-s,0,0,-1},{ s, s,-s,0,0,-1},{ s, s,-s,0,0,-1},{-s, s,-s,0,0,-1},{-s,-s,-s,0,0,-1},
 {-s,-s, s,0,0,1},{ s,-s, s,0,0,1},{ s, s, s,0,0,1},{ s, s, s,0,0,1},{-s, s, s,0,0,1},{-s,-s, s,0,0,1},
 {-s, s,-s,0,1,0},{ s, s,-s,0,1,0},{ s, s, s,0,1,0},{ s, s, s,0,1,0},{-s, s, s,0,1,0},{-s, s,-s,0,1,0},
 {-s,-s,-s,0,-1,0},{ s,-s,-s,0,-1,0},{ s,-s, s,0,-1,0},{ s,-s, s,0,-1,0},{-s,-s, s,0,-1,0},{-s,-s,-s,0,-1,0},
 { s,-s,-s,1,0,0},{ s, s,-s,1,0,0},{ s, s, s,1,0,0},{ s, s, s,1,0,0},{ s,-s, s,1,0,0},{ s,-s,-s,1,0,0},
 {-s,-s,-s,-1,0,0},{-s, s,-s,-1,0,0},{-s, s, s,-1,0,0},{-s, s, s,-1,0,0},{-s,-s, s,-1,0,0},{-s,-s,-s,-1,0,0},
 };
 for(auto &p:c) m.v.push_back({p.x,p.y,p.z,p.nx,p.ny,p.nz,1,1,1});
 for(int k=0;k<36;k++) m.i.push_back(k);
 return m;
}
inline Mesh GenPlane(){
 Mesh m; float s=0.5f;
 Vertex v[4]={{-s,0,-s,0,1,0,1,1,1},{s,0,-s,0,1,0,1,1,1},{s,0,s,0,1,0,1,1,1},{-s,0,s,0,1,0,1,1,1}};
 for(auto &a:v) m.v.push_back(a);
 m.i={0,1,2,2,3,0}; return m;
}
inline Mesh GenSphere(int seg=24){
 Mesh m;
 for(int y=0;y<=seg;y++){ float v=float(y)/seg; float phi=v*3.14159f;
  for(int x=0;x<=seg;x++){ float u=float(x)/seg; float theta=u*6.28318f;
   float sx=sinf(phi)*cosf(theta); float sy=cosf(phi); float sz=sinf(phi)*sinf(theta);
   m.v.push_back({sx*0.5f,sy*0.5f,sz*0.5f,sx,sy,sz,1,1,1});
  }}
 for(int y=0;y<seg;y++) for(int x=0;x<seg;x++){ int a=y*(seg+1)+x, b=a+seg+1; m.i.insert(m.i.end(),{ (uint32_t)a,(uint32_t)b,(uint32_t)a+1, (uint32_t)b,(uint32_t)b+1,(uint32_t)a+1});}
 return m;
}
inline Mesh GenCylinder(int seg=24){
 Mesh m;
 for(int i=0;i<=seg;i++){ float t=float(i)/seg*6.28318f; float x=cosf(t)*0.5f, z=sinf(t)*0.5f; m.v.push_back({x,-0.5f,z,x,0,z,1,1,1}); m.v.push_back({x,0.5f,z,x,0,z,1,1,1});}
 for(int i=0;i<seg;i++){ int a=i*2; m.i.insert(m.i.end(),{(uint32_t)a,(uint32_t)a+2,(uint32_t)a+1,(uint32_t)a+1,(uint32_t)a+2,(uint32_t)a+3});}
 return m;
}
inline Mesh GenTorus(float R=0.5f,float r=0.2f,int seg=24){
 Mesh m;
 for(int i=0;i<=seg;i++) for(int j=0;j<=seg;j++){ float u=float(i)/seg*6.28318f, v=float(j)/seg*6.28318f; float x=(R+r*cosf(v))*cosf(u), y=r*sinf(v), z=(R+r*cosf(v))*sinf(u); float nx=cosf(v)*cosf(u), ny=sinf(v), nz=cosf(v)*sinf(u); m.v.push_back({x,y,z,nx,ny,nz,1,1,1});}
 for(int i=0;i<seg;i++) for(int j=0;j<seg;j++){ int a=i*(seg+1)+j; int b=a+seg+1; m.i.insert(m.i.end(),{(uint32_t)a,(uint32_t)b,(uint32_t)a+1,(uint32_t)b,(uint32_t)b+1,(uint32_t)a+1});}
 return m;
}
inline Mesh LoadOBJ(const char* path){
 Mesh m; std::vector<std::array<float,3>> pos; std::ifstream f(path); std::string line;
 while(std::getline(f,line)){
  std::istringstream s(line); char t;
  if(line.rfind("v ",0)==0){ float x,y,z; s>>t>>x>>y>>z; pos.push_back({x,y,z}); }
  else if(line.rfind("f ",0)==0){ int i0,i1,i2; s>>t>>i0>>i1>>i2; for(int idx:{i0,i1,i2}){ auto p=pos[idx-1]; m.v.push_back({p[0],p[1],p[2],0,1,0,1,1,1}); } m.i.push_back(m.v.size()-3); m.i.push_back(m.v.size()-2); m.i.push_back(m.v.size()-1); }
 }
 if(m.v.empty()) return GenCube();
 return m;
}
