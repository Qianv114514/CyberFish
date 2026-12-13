#include "cyberfish/ecosystem_presentation.hpp"
#include "cyberfish/ecosystem_save.hpp"
#include "esp_aquarium.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>

namespace eco=cyberfish::eco;
namespace esp=cyberfish::esp;
using Frame=std::array<std::uint16_t,esp::pixelCount>;
using Band=std::array<std::uint16_t,esp::width*esp::rowsPerTransfer>;

bool verify(eco::HabitatType habitat,Frame& pixels) {
    eco::Ecosystem aquarium(habitat,eco::Profile::Embedded);
    eco::Presentation view(habitat,eco::Profile::Embedded);
    const auto food=habitat==eco::HabitatType::Marine ? eco::FoodType::Plankton:eco::FoodType::Pellets;
    if (!aquarium.apply({eco::CommandKind::Feed,food,{.44F,.38F},.6F})) return false;
    for (int i=0;i<82;++i) {
        const auto steps=aquarium.advance(.05);
        view.update(aquarium.snapshot(),steps);
    }
    const auto state=aquarium.snapshot();
    view.update(state,0);
    const auto a=view.actors();
    const auto count=habitat==eco::HabitatType::Marine ? 0u:4u;
    if (a.fish.size()!=count || !a.food.size() || a.fish.size()+a.animals.size()!=state.state().size) return false;
    if (!esp::renderActorsRows(pixels,0,esp::height,view.background(),a,view.time())) return false;
    Band band{};
    for (int row=0;row<esp::height;row+=esp::rowsPerTransfer) {
        if (!esp::renderActorsRows(band,row,esp::rowsPerTransfer,view.background(),a,view.time())) return false;
        if (!std::equal(band.begin(),band.end(),pixels.begin()+esp::width*row)) return false;
    }
    return aquarium.snapshot().state().rng==state.state().rng;
}

bool interpolatesWithoutAdvancing() {
    eco::Ecosystem aquarium(eco::HabitatType::Marine,eco::Profile::Desktop,77);
    eco::Presentation view(eco::HabitatType::Marine,eco::Profile::Desktop);
    auto previous=aquarium.snapshot().state();
    previous.organisms[0].phase=.997F;
    if (aquarium.restore(previous)!=eco::StateError::None) return false;
    if (aquarium.advance(.075)!=1) return false;
    const auto next=aquarium.snapshot();
    if (std::abs(aquarium.renderFraction()-.5F)>.0001F) return false;
    view.update(next,1,.5F,&previous);
    const auto animal=*view.actors().animals.begin();
    const auto midway=(previous.organisms[0].position+next.state().organisms[0].position)*120.F;
    return (animal.position-midway).lengthSquared()<1e-7F &&
           (animal.animation>.98F || animal.animation<.02F) &&
           next.state().organisms[0].phase<.03F &&
           aquarium.snapshot().state().tick==next.state().tick &&
           aquarium.snapshot().state().rng==next.state().rng;
}

int main(int argc,char** argv) {
    static Frame pixels{};
    if (!verify(eco::HabitatType::Freshwater,pixels) || !verify(eco::HabitatType::Marine,pixels)) return 1;
    if (!interpolatesWithoutAdvancing()) {
        std::cerr<<"FAIL: Plan12 interpolation crosses the phase seam and preserves simulation state\n";
        return 1;
    }
    if (argc==2) {
        std::ofstream out(argv[1],std::ios::binary);
        out<<"P6\n240 240\n255\n";
        for (auto v:pixels) {
            const unsigned r=v>>11,g=(v>>5)&63,b=v&31;
            const char rgb[]={static_cast<char>(r*255/31),static_cast<char>(g*255/63),static_cast<char>(b*255/31)};
            out.write(rgb,sizeof(rgb));
        }
        if (!out) return 1;
    }
    std::cout<<"PASS: both ecological profiles render; their 12-row bands match the full RGB565 frame\n"
             <<"state_bytes="<<sizeof(eco::EcosystemState)<<" snapshot_bytes="<<sizeof(eco::WorldSnapshot)
             <<" presentation_object_bytes="<<sizeof(eco::Presentation)
             <<" storage_buffer_bytes="<<sizeof(eco::SaveBytes)<<" rgb565_band_bytes="<<sizeof(Band)<<'\n';
}
