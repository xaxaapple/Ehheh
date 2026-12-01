#include "slicer.h"
#include <map>
#include <tuple>
#include <algorithm>

namespace fs {

float Mesh::volume() const {
    double v=0;
    for(size_t i=0;i+2<idx.size();i+=3){
        V3 a=verts[idx[i]].p,b=verts[idx[i+1]].p,c=verts[idx[i+2]].p;
        v+=dot(a,cross(b,c))/6.0;
    }
    return (float)v;
}
V3 Mesh::centroid() const {
    double cx=0,cy=0,cz=0,vol=0;
    for(size_t i=0;i+2<idx.size();i+=3){
        V3 a=verts[idx[i]].p,b=verts[idx[i+1]].p,c=verts[idx[i+2]].p;
        double dv=dot(a,cross(b,c))/6.0; vol+=dv;
        cx+=dv*(a.x+b.x+c.x)/4; cy+=dv*(a.y+b.y+c.y)/4; cz+=dv*(a.z+b.z+c.z)/4;
    }
    if(std::fabs(vol)<1e-20) return {};
    return {(float)(cx/vol),(float)(cy/vol),(float)(cz/vol)};
}

namespace {
inline Vertex lerpV(const Vertex&a,const Vertex&b,float t){
    Vertex r; r.p=a.p+(b.p-a.p)*t; r.n=norm(a.n+(b.n-a.n)*t);
    r.u=a.u+(b.u-a.u)*t; r.v=a.v+(b.v-a.v)*t; return r;
}
}

SliceResult slice(const Mesh& src, const Plane& pl, float capScale){
    SliceResult R;
    const float eps=1e-6f;
    std::vector<float> d(src.verts.size());
    bool anyPos=false, anyNeg=false;
    for(size_t i=0;i<src.verts.size();++i){
        d[i]=pl.dist(src.verts[i].p);
        if(std::fabs(d[i])<eps) d[i]=0.f;
        anyPos|=d[i]>0; anyNeg|=d[i]<0;
    }
    if(!(anyPos&&anyNeg)) return R;
    R.cut=true;

    Mesh* side[2]={&R.above,&R.below};
    std::vector<int> remap[2]={std::vector<int>(src.verts.size(),-1),std::vector<int>(src.verts.size(),-1)};
    auto vtx=[&](int s,int i)->uint32_t{
        if(remap[s][i]<0){remap[s][i]=(int)side[s]->verts.size();side[s]->verts.push_back(src.verts[i]);}
        return (uint32_t)remap[s][i];
    };
    std::map<std::pair<int,int>,std::pair<uint32_t,uint32_t>> cutV;
    auto cutVertex=[&](int a,int b)->std::pair<uint32_t,uint32_t>{
        int lo=std::min(a,b),hi=std::max(a,b);
        auto k=std::make_pair(lo,hi);
        auto it=cutV.find(k); if(it!=cutV.end()) return it->second;
        float t=d[lo]/(d[lo]-d[hi]);
        Vertex v=lerpV(src.verts[lo],src.verts[hi],t);
        uint32_t ia=(uint32_t)R.above.verts.size(); R.above.verts.push_back(v);
        uint32_t ib=(uint32_t)R.below.verts.size(); R.below.verts.push_back(v);
        return cutV[k]={ia,ib};
    };
    std::vector<int> onA(src.verts.size(),-1), onB(src.verts.size(),-1);
    auto onV=[&](int i)->std::pair<uint32_t,uint32_t>{
        if(onA[i]<0){
            onA[i]=(int)R.above.verts.size(); R.above.verts.push_back(src.verts[i]);
            onB[i]=(int)R.below.verts.size(); R.below.verts.push_back(src.verts[i]);
        }
        return {(uint32_t)onA[i],(uint32_t)onB[i]};
    };
    auto emit=[&](Mesh&M,const std::vector<uint32_t>&poly){
        for(size_t k=1;k+1<poly.size();++k){M.idx.push_back(poly[0]);M.idx.push_back(poly[k]);M.idx.push_back(poly[k+1]);}
    };
    std::vector<std::pair<V3,V3>> segs;
    for(size_t t=0;t+2<src.idx.size();t+=3){
        int tri[3]={(int)src.idx[t],(int)src.idx[t+1],(int)src.idx[t+2]};
        std::vector<uint32_t> polyA,polyB;
        std::vector<V3> cutPts;
        for(int k=0;k<3;++k){
            int i=tri[k], j=tri[(k+1)%3];
            float di=d[i],dj=d[j];
            if(di>0) polyA.push_back(vtx(0,i));
            else if(di<0) polyB.push_back(vtx(1,i));
            else {auto o=onV(i);polyA.push_back(o.first);polyB.push_back(o.second);cutPts.push_back(src.verts[i].p);}
            if((di>0&&dj<0)||(di<0&&dj>0)){
                auto c=cutVertex(i,j);
                polyA.push_back(c.first); polyB.push_back(c.second);
                cutPts.push_back(R.above.verts[c.first].p);
            }
        }
        if(polyA.size()>=3) emit(R.above,polyA);
        if(polyB.size()>=3) emit(R.below,polyB);
        if(cutPts.size()==2){
            // An edge lying exactly on the plane is shared by two triangles; record it once
            // (from the triangle whose third vertex is on the positive side).
            int onCount=0; float third=0;
            for(int k=0;k<3;++k){ if(d[tri[k]]==0) ++onCount; else third=d[tri[k]]; }
            if(onCount<2 || third>0) segs.push_back({cutPts[0],cutPts[1]});
        }
    }
    auto key=[&](V3 p){return std::make_tuple((long)std::lround(p.x*1e5f),(long)std::lround(p.y*1e5f),(long)std::lround(p.z*1e5f));};
    std::map<std::tuple<long,long,long>,std::vector<int>> adj;
    for(size_t s=0;s<segs.size();++s){adj[key(segs[s].first)].push_back((int)s);adj[key(segs[s].second)].push_back((int)s);}
    std::vector<char> used(segs.size(),0);
    for(size_t s=0;s<segs.size();++s){
        if(used[s]) continue;
        std::vector<V3> loop; used[s]=1;
        V3 start=segs[s].first, cur=segs[s].second; loop.push_back(start);
        for(int guard=0;guard<(int)segs.size()+2;++guard){
            if(key(cur)==key(start)) break;
            loop.push_back(cur);
            bool found=false;
            for(int n:adj[key(cur)]){
                if(used[n]) continue;
                used[n]=1; found=true;
                cur = key(segs[n].first)==key(cur)?segs[n].second:segs[n].first; break;
            }
            if(!found) break;
        }
        if(loop.size()>=3) R.contours.push_back(loop);
    }
    // Caps: fan around loop centroid (exact for star-shaped sections, i.e. fruit).
    V3 n=pl.n;
    V3 t1=norm(std::fabs(n.x)<0.9f?cross(n,V3{1,0,0}):cross(n,V3{0,1,0}));
    V3 t2=cross(n,t1);
    for(auto& loop:R.contours){
        V3 c{0,0,0}; for(auto&p:loop)c=c+p; c=c*(1.f/loop.size());
        auto addCap=[&](Mesh&M,V3 outward){
            uint32_t base=(uint32_t)M.verts.size();
            auto mkv=[&](V3 p){Vertex v;v.p=p;v.n=outward;v.u=dot(p-c,t1)*capScale+0.5f;v.v=dot(p-c,t2)*capScale+0.5f;return v;};
            M.verts.push_back(mkv(c));
            for(auto&p:loop)M.verts.push_back(mkv(p));
            uint32_t N=(uint32_t)loop.size();
            for(uint32_t i=0;i<N;++i){
                uint32_t a=base+1+i,b=base+1+(i+1)%N;
                // orient each triangle so its geometric normal faces outward
                bool ok=dot(cross(M.verts[a].p-M.verts[base].p,M.verts[b].p-M.verts[base].p),outward)>0;
                size_t before=M.idx.size();
                M.idx.push_back(base);
                M.idx.push_back(ok?a:b);
                M.idx.push_back(ok?b:a);
                M.capIdx.push_back((uint32_t)before);
            }
        };
        addCap(R.above,n*-1.f);  // above half lies on +n side: outward at the cut is -n
        addCap(R.below,n);
    }
    return R;
}

} // namespace fs
