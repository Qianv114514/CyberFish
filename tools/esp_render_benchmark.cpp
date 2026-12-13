#include "esp_aquarium.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string_view>

int main(int argc, char** argv) {
    using namespace cyberfish;
    using Clock = std::chrono::steady_clock;
    constexpr std::size_t frames = 180;
    std::array<std::uint16_t, esp::width * esp::rowsPerTransfer> band{};
    const bool habitats = argc==2 && std::string_view(argv[1])=="--habitats";
    if (argc>1 && !habitats) return 2;
    if (habitats) std::cout << "habitat,";
    std::cout << "phase,frames,mean_ms,p95_ms,p99_ms,max_ms,band_bytes\n";
    std::cout << std::fixed << std::setprecision(4);
    const auto measure = [&](const char* label,Habitat habitat,double phase) {
        SimulationWorld world(esp::displayConfig(habitat));
        world.environment().lockPhase(phase);
        std::array<double, frames> timings{};
        for (std::size_t frame = 0; frame < frames + 30; ++frame) {
            world.advance(1.0 / 30.0);
            const auto start = Clock::now();
            for (int y = 0; y < esp::height; y += esp::rowsPerTransfer)
                if (!esp::renderRows(band, y, esp::rowsPerTransfer, world)) return false;
            const auto elapsed = Clock::now() - start;
            if (frame >= 30)
                timings[frame - 30] = std::chrono::duration<double, std::milli>(elapsed).count();
        }
        std::sort(timings.begin(), timings.end());
        const auto mean = std::accumulate(timings.begin(), timings.end(), 0.0) / timings.size();
        if (habitats) std::cout << label << ',';
        std::cout << phase << ',' << frames << ',' << mean << ',' << timings[170] << ','
                  << timings[178] << ',' << timings.back() << ',' << sizeof(band) << '\n';
        return true;
    };
    for (double phase : {.25, .75}) {
        if (!measure("classic",Habitat::Classic,phase)) return 1;
        if (habitats && (!measure("freshwater",Habitat::Freshwater,phase) ||
                         !measure("marine",Habitat::Marine,phase))) return 1;
    }
}
