#include "esp_aquarium.hpp"
#include "panel.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>

namespace {
namespace scene = cyberfish::esp;
namespace board = cyberfish::board;

constexpr unsigned framePeriodUs = 1000000U / 30U;
alignas(4) std::array<std::uint16_t, scene::width * scene::rowsPerTransfer> band{};
static_assert(sizeof(band) == 5760);
static_assert(scene::width == board::lcdWidth && scene::height == board::lcdHeight);
static_assert(scene::height % scene::rowsPerTransfer == 0);

cyberfish::SimulationWorld& aquarium() {
    static cyberfish::SimulationWorld world(scene::displayConfig(cyberfish::Habitat::Freshwater));
    return world;
}

struct FrameStats {
    unsigned frames{};
    unsigned simulationUs{};
    unsigned drawUs{};
    unsigned transferUs{};
    unsigned previousReport{};

    void report(unsigned now) {
        const unsigned elapsed = now - previousReport;
        if (elapsed < 2000000U) return;
        Serial.printf("frames=%u interval_us=%u sim_us=%u render_us=%u lcd_us=%u "
                       "heap=%u psram=%u dropped_ms=%.3f\n",
                       frames, elapsed, simulationUs / frames, drawUs / frames, transferUs / frames,
                       ESP.getFreeHeap(), ESP.getFreePsram(), aquarium().droppedTime() * 1000.0);
        *this = {};
        previousReport = now;
    }
};

FrameStats stats;
bool panelReady = false;
unsigned lastFrame{};
}

void setup() {
    Serial.begin(115200);
    panelReady = board::beginPanel();
    if (!panelReady) {
        Serial.println("LCD init failed");
        return;
    }
    aquarium().setTilt({0.08F, -0.015F});
    lastFrame = stats.previousReport = micros();
}

void loop() {
    const unsigned start = micros();
    const unsigned elapsed = start - lastFrame;
    if (!panelReady || elapsed < framePeriodUs) {
        delay(1);
        return;
    }
    lastFrame = start;
    auto& world = aquarium();
    if (Serial.available()) {
        const int command = Serial.read();
        const bool marine = world.config().habitat == cyberfish::Habitat::Marine;
        if (command == 'h') {
            world.setHabitat(marine ? cyberfish::Habitat::Freshwater : cyberfish::Habitat::Marine);
            world.setTilt({0.08F,-0.015F});
        } else if (command == 'f') {
            if (marine) world.disturb({120,115},{0,-36},34);
            else (void)world.tryFeed({120,8});
        }
    }
    world.advance(elapsed * 1e-6);
    stats.simulationUs += micros() - start;
    for (int y = 0; y < scene::height; y += scene::rowsPerTransfer) {
        const unsigned beforeDraw = micros();
        if (!scene::renderRows(band, y, scene::rowsPerTransfer, world)) std::abort();
        const unsigned beforeTransfer = micros();
        stats.drawUs += beforeTransfer - beforeDraw;
        // The mutable RGB565 overload writes high byte first and returns after SPI completes.
        board::panel.draw16bitRGBBitmap(0, y, band.data(), scene::width, scene::rowsPerTransfer);
        stats.transferUs += micros() - beforeTransfer;
    }
    ++stats.frames;
    stats.report(micros());
    delay(1);
}
