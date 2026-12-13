#include "cyberfish/ecosystem_presentation.hpp"
#include "esp_aquarium.hpp"
#include <Arduino_GFX_Library.h>
#include "panel.hpp"

namespace {
namespace eco=cyberfish::eco;
namespace lcd=cyberfish::esp;
namespace board=cyberfish::board;
constexpr auto habitat=eco::HabitatType::Freshwater;
eco::Ecosystem world(habitat,eco::Profile::Embedded);
eco::Presentation& view() {
    static eco::Presentation result(habitat,eco::Profile::Embedded);
    return result;
}
alignas(4) std::array<std::uint16_t,lcd::width*lcd::rowsPerTransfer> band{};
static_assert(sizeof(band)==5760);
static_assert(sizeof(eco::EcosystemState)<1024);
unsigned previous{};
bool ready{};
#ifdef CYBERFISH_PRISM_STATS
struct FrameStats {
    unsigned start{}, frames{}, simulation{}, render{}, transfer{}, longest{};
    void complete(unsigned frameStart, unsigned gap) {
        ++frames;
        if (gap>longest) longest=gap;
        const unsigned interval=frameStart-start;
        if (interval<2000000U) return;
        Serial.printf("R3 frames=%u interval_us=%u sim_us=%u render_us=%u lcd_us=%u "
                      "heap=%u psram=%u max_gap_us=%u\n",
                      frames,interval,simulation/frames,render/frames,transfer/frames,
                      ESP.getFreeHeap(),ESP.getFreePsram(),longest);
        *this=FrameStats{frameStart};
    }
} stats;
#endif
}

void setup() {
#ifdef CYBERFISH_PRISM_STATS
    Serial.begin(115200);
#endif
    ready=board::beginPanel();
    if (ready) view().update(world.snapshot(),0);
#ifdef CYBERFISH_PRISM_STATS
    Serial.printf("R3 panel_init=%u psram_bytes=%u\n",unsigned(ready),ESP.getPsramSize());
#endif
    previous=micros();
#ifdef CYBERFISH_PRISM_STATS
    stats.start=previous;
#endif
}
void loop() {
    const unsigned now=micros();
    const unsigned elapsed=now-previous;
    if (!ready || elapsed<1000000U/24U) { delay(1); return; }
    previous=now;
    const auto n=world.advance(elapsed*1e-6);
    auto& presentation=view();
    presentation.update(world.snapshot(),n);
    const auto actors=presentation.actors();
#ifdef CYBERFISH_PRISM_STATS
    stats.simulation+=micros()-now;
#endif
    for (int y=0;y<lcd::height;y+=lcd::rowsPerTransfer) {
#ifdef CYBERFISH_PRISM_STATS
        const unsigned beforeDraw=micros();
#endif
        if (!lcd::renderActorsRows(band,y,lcd::rowsPerTransfer,presentation.background(),actors,presentation.time()))
            return;
#ifdef CYBERFISH_PRISM_STATS
        const unsigned beforeTransfer=micros();
        stats.render+=beforeTransfer-beforeDraw;
#endif
        board::panel.draw16bitRGBBitmap(0,y,band.data(),lcd::width,lcd::rowsPerTransfer);
#ifdef CYBERFISH_PRISM_STATS
        stats.transfer+=micros()-beforeTransfer;
#endif
    }
#ifdef CYBERFISH_PRISM_STATS
    stats.complete(now,elapsed);
#endif
}
