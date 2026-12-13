#include "cyberfish/plant_ecology.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace cyberfish::eco;
void check(bool value,const char* label){if(!value){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}}
int main(){
    PlantEcology plants;
    check(plants.size()==2,"bounded freshwater prototype starts with two isolated plants");
    const auto initial=plants.snapshot();
    PlantResources bright{.nutrients=.50F,.debris=.10F,.light=.90F,.flow=.30F};
    for(unsigned i=0;i<PlantEcology::ticksPerSecond*3600*24;++i) plants.tick(bright);
    const auto grown=plants.snapshot();
    check(grown[0].biomass>initial[0].biomass,"well-lit plant grows");
    check(bright.nutrients<.50F,"growth debits nutrient stock");
    check(plants.diagnostics().nutrientResidual<1e-5,"nutrient ledger closes");
    check(grown[0].biomass<=plants.definition(grown[0].kind).biomassCapacity,"biomass is bounded");
    check(std::abs(grown[0].rootBiomass+grown[0].canopyBiomass-grown[0].biomass)<1e-6F,"root and canopy biomass partitions close");
    check(std::isfinite(grown[0].health)&&grown[0].health>=0&&grown[0].health<=1,"health remains finite and bounded");
    PlantResources dark{.nutrients=.50F,.debris=.10F,.light=0,.flow=0};
    PlantEcology stressed;
    for(unsigned i=0;i<PlantEcology::ticksPerSecond*3600*24;++i) stressed.tick(dark);
    check(stressed.snapshot()[0].health<.95F,"darkness causes gradual stress");
    check(dark.debris>.10F,"senescence transfers bounded matter to debris");
    check(stressed.snapshot()[0].stage==PlantStage::Stressed||stressed.snapshot()[0].stage==PlantStage::Declining,"stress stage explains condition");
    PlantEcology repeat;
    PlantResources repeatResources{.nutrients=.50F,.debris=.10F,.light=.90F,.flow=.30F};
    for(unsigned i=0;i<PlantEcology::ticksPerSecond*3600*24;++i) repeat.tick(repeatResources);
    check(repeat.snapshot()[0].biomass==grown[0].biomass&&repeatResources.nutrients==bright.nutrients,"fixed-step replay is deterministic");
    PlantEcology starved;
    PlantResources empty{.nutrients=0,.debris=1,.light=.8F,.flow=0};
    for(unsigned i=0;i<PlantEcology::ticksPerSecond*3600*24;++i) starved.tick(empty);
    check(starved.snapshot()[0].biomass<=initial[0].biomass,"no nutrient stock means no growth");
    check(empty.nutrients==0&&empty.debris==1,"resource pools remain within capacity");
    check(PlantEcology::capacity==8&&PlantEcology::habitatPoint(PlantKind::StemCanopy,2).y<.90F,"bounded storage and existing root route");
    PlantEcology invalidInputs;
    PlantResources malformed{.nutrients=std::numeric_limits<float>::quiet_NaN(),.debris=std::numeric_limits<float>::infinity(),.light=std::numeric_limits<float>::quiet_NaN(),.flow=-1};
    invalidInputs.tick(malformed);
    const auto safe=invalidInputs.snapshot()[0];
    check(malformed.nutrients==0&&malformed.debris==0,"nonfinite stock inputs are clamped to valid bounds");
    check(std::isfinite(safe.biomass)&&std::isfinite(safe.health)&&safe.biomass>=0,"nonfinite environment cannot poison plant state");
    PlantEcology cadence;
    PlantResources cadenceStock{.nutrients=.5F,.debris=.1F,.light=.9F,.flow=.1F};
    const auto beforeCadence=cadence.snapshot()[0].biomass;
    for(unsigned i=0;i<PlantEcology::ticksPerSecond-1;++i)cadence.tick(cadenceStock);
    check(cadence.snapshot()[0].biomass==beforeCadence,"plant state waits for a one-second ecological update");
    cadence.tick(cadenceStock);
    check(cadence.diagnostics().nutrientUptake>0,"one-second update resolves resource transfers above float precision");
    std::cout<<"PASS: bounded plant lifecycle, nutrient accounting, and stress response\n";
}
