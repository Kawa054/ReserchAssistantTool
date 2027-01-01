#include "OrigamiModeler.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    OrigamiDataManager manager;
    OrigamiData d;
    d.n=2; d.N=10;
    d.l_L=d.l_R={1,1};
    d.l_M={1,1};
    d.k={0,0};
    d.sigma={"M","M"};
    DiagramSettings settings{};
    settings.param_N=d.N;
    settings.max_iterations=3;
    settings.allow_negative_values=true;
    manager.SetData(d);
    OrigamiModeler model(&manager);
    model.Initialize(settings,.45,1.2);
    assert(model.Step(settings));
    assert(model.GetCurrentMesh().indices.size()==120);
    // The first stage is unchanged. The second now has no sphere intersection.
    d.l_M[1]=4;
    for (bool asymmetric : {false,true}) {
        if (asymmetric) d.l_R[0]=.99;
        manager.SetData(d);
        model.Initialize(settings,.45,1.2);
        for (int attempt=0;attempt<2;++attempt) {
            assert(!model.Step(settings));
            assert(model.GetCurrentStep()==0);
            assert(model.GetCurrentMesh().vertices.size()==20);
            assert(model.GetCurrentMesh().indices.empty());
        }
    }
    std::cout<<"Failed stages roll back the entire ring, including on retry.\n";
}
