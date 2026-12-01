// Plane slicer for closed triangle meshes. Produces two watertight halves with
// generated flesh caps, plus the cut contour (used for juice emission).
#pragma once
#include <vector>
#include <cstdint>
#include <cmath>

namespace fs {

struct V3 { float x=0,y=0,z=0; };
inline V3 operator+(V3 a,V3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline V3 operator-(V3 a,V3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline V3 operator*(V3 a,float s){return {a.x*s,a.y*s,a.z*s};}
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline V3 cross(V3 a,V3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float len(V3 a){return std::sqrt(dot(a,a));}
inline V3 norm(V3 a){float l=len(a);return l>1e-20f?a*(1.f/l):V3{0,0,1};}

struct Vertex { V3 p, n; float u=0, v=0; };

struct Mesh {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;       // triangle list
    std::vector<uint32_t> capIdx;    // offsets into idx of cap triangles (flesh material)
    float volume() const;
    V3 centroid() const;
};

struct Plane { V3 n; float d; float dist(V3 p) const { return dot(n,p)-d; } };

struct SliceResult {
    bool cut = false;
    Mesh above, below;                      // above = positive side of plane
    std::vector<std::vector<V3>> contours;  // closed cut loops (model space)
};

// capScale: world units -> uv units for the flesh texture on caps.
SliceResult slice(const Mesh& m, const Plane& pl, float capScale = 1.f);

} // namespace fs
