#include "Arduino_GFX_Library.h"
#include "cyberfish/ecosystem_presentation.hpp"
#include "esp_aquarium.hpp"
#include <cmath>

void setup();
void loop();
int main() {
    namespace eco=cyberfish::eco;
    constexpr auto habitat=eco::HabitatType::Freshwater;
    eco::Ecosystem world(habitat,eco::Profile::Embedded);
    eco::Presentation view(habitat,eco::Profile::Embedded);
    view.update(world.snapshot(),0);
    const unsigned start=0xffffffffU-900000U; // Cross micros() wrap during the first sample.
    clockUs=start;
    setup();
    std::array<uint16_t,240*240> expected{};
    for (unsigned i=1;i<=80;++i) {
        bands=0;
        clockUs=start+i*50000U;
        loop();
        if (bands!=20) return 1;
        const auto ticks=world.advance(.05);
        view.update(world.snapshot(),ticks);
        const auto actors=view.actors();
        if (actors.swim.size()!=4) return 2;
        for (const auto& pose:actors.swim)
            if (!pose.heading.isFinite() || std::abs(pose.heading.length()-1.F)>.001F) return 3;
        if (!cyberfish::esp::renderActorsRows(expected,0,240,view.background(),actors,view.time())
            || expected!=capture) return 4;
    }
    const std::string sample="frames=40 interval_us=2000000 sim_us=0 render_us=0 lcd_us=20000 heap=123456 psram=7000000";
    const auto first=Serial.output.find(sample);
    if (first==std::string::npos || Serial.output.find(sample,first+1)==std::string::npos) {
        std::fprintf(stderr,"Unexpected telemetry: %s\n",Serial.output.c_str());
        return 5;
    }
    return 0;
}
