#include "../core/slicer.h"
#include <cstdio>
#include <map>
#include <tuple>
using namespace fs;

static Mesh sphere(int seg,int ring,float r){
    Mesh m;
    for(int i=0;i<=ring;++i){float th=M_PI*i/ring;
        for(int j=0;j<=seg;++j){float ph=2*M_PI*j/seg;
            Vertex v; v.n={std::sin(th)*std::cos(ph),std::cos(th),std::sin(th)*std::sin(ph)}; v.p=v.n*r; v.u=(float)j/seg; v.v=(float)i/ring; m.verts.push_back(v);}}
    for(int i=0;i<ring;++i)for(int j=0;j<seg;++j){
        uint32_t a=i*(seg+1)+j,b=a+1,c=a+seg+1,d=c+1;
        if(i!=0){m.idx.push_back(a);m.idx.push_back(b);m.idx.push_back(c);}
        if(i!=ring-1){m.idx.push_back(b);m.idx.push_back(d);m.idx.push_back(c);}
    }
    return m;
}
typedef std::tuple<long,long,long> K;
static K key(V3 p){return K((long)std::lround(p.x*1e4f),(long)std::lround(p.y*1e4f),(long)std::lround(p.z*1e4f));}
// Closed mesh: every directed edge must be matched by its reverse (position-welded).
static int openEdges(const Mesh& m){
    std::map<std::pair<K,K>,int> e;
    for(size_t i=0;i+2<m.idx.size();i+=3)for(int k=0;k<3;++k){
        K a=key(m.verts[m.idx[i+k]].p),b=key(m.verts[m.idx[i+(k+1)%3]].p);
        if(a==b) continue;
        e[{a,b}]++;
    }
    int bad=0;
    for(auto&kv:e){ auto rev=std::make_pair(kv.first.second,kv.first.first);
        auto it=e.find(rev); int r=it==e.end()?0:it->second; if(kv.second!=r) ++bad; }
    return bad;
}
int main(){
    Mesh s=sphere(64,48,1.f);
    float V0=s.volume();
    int fails=0;
    struct T{V3 n;float d;} tests[]={{{0,1,0},0.f},{{1,0,0},0.3f},{norm({1,1,0.3f}),-0.2f},{norm({0.2f,0.9f,0.4f}),0.55f}};
    for(auto&t:tests){
        auto r=slice(s,{t.n,t.d},1.f);
        float va=r.above.volume(), vb=r.below.volume();
        int oe=openEdges(r.above)+openEdges(r.below);
        printf("n=(%.2f %.2f %.2f) d=%.2f cut=%d loops=%zu V0=%.4f above=%.4f below=%.4f sum=%.4f openEdges=%d\n",
            t.n.x,t.n.y,t.n.z,t.d,r.cut,r.contours.size(),V0,va,vb,va+vb,oe);
        if(!r.cut||r.contours.size()!=1||va<=0||vb<=0||std::fabs(va+vb-V0)>2e-3f*V0||oe!=0) ++fails;
    }
    printf(fails?"FAIL\n":"ALL OK\n"); return fails;
}
