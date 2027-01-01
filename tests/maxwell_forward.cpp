// Run against the optional research inputs produced by scripts/maxwell_forward.py.
#include "BoundaryDesignIO.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <map>
#include <algorithm>

int main(int argc,char** argv) {
    for (int i=1;i<argc;++i) {
        const std::string path=argv[i];
        nlohmann::json j;
        std::ifstream(path)>>j;
        boundary::Design d;
        boundary::loadDesign(j,d);
        auto& p=d.maxwell;
        auto e=boundary::propagate(p,d.rings);
        std::cout<<path<<"  "<<e.completed()<<"/"<<d.rings<<" residual "<<e.maxReplayError
                 <<" closed "<<e.closed<<" "<<e.error<<std::endl;
        assert(e.closed && e.completed()==d.rings && e.maxReplayError<1e-7);
        assert(e.vertices.size()==6*p.N*d.rings && e.indices.size()==36*p.N*d.rings);
        std::map<std::pair<unsigned,unsigned>,int> edges;
        for (int t=0;t<int(e.indices.size());t+=3) for (int k=0;k<3;++k) {
            auto a=e.indices[t+k], b=e.indices[t+(k+1)%3];
            assert(a<e.vertices.size() && b<e.vertices.size() && a!=b);
            ++edges[std::minmax(a,b)];
        }
        for (auto& edge:edges) assert(edge.second==2);
        std::ofstream obj(path+".obj");
        obj<<std::setprecision(17);
        for (auto v:e.vertices) obj<<"v "<<v.x<<" "<<v.y<<" "<<v.z<<"\n";
        for (int k=0;k<int(e.indices.size());k+=3)
            obj<<"f "<<e.indices[k]+1<<" "<<e.indices[k+1]+1<<" "<<e.indices[k+2]+1<<"\n";
        boundary::Design round;
        boundary::loadDesign(nlohmann::json::parse(boundary::serialize(d)),round);
        assert(boundary::propagate(round.maxwell,d.rings).vertices==e.vertices);
        p.replay=false;
        auto free=boundary::propagate(p,d.rings);
        std::cout<<"uninterrupted double "<<free.completed()<<" / "<<d.rings<<" "<<free.error<<std::endl;
        auto corrupted=std::make_shared<boundary::Material>(*p.material);
        corrupted->checkpoints[2][0].x+=.1;
        p.material=corrupted;
        p.replay=true;
        auto bad=boundary::propagate(p,d.rings);
        assert(bad.completed()==2 && bad.error.find("Checkpoint")!=std::string::npos);
    }
}
