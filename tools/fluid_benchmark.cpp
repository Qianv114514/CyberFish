#include "cyberfish/pic_flip_fluid.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>

int main() {
    constexpr int steps = 360;
    std::cout << "grid,particles,steps,elapsed_ms,step_us,memory_bytes\n";
    for (const auto [width, height] : {std::pair<std::size_t, std::size_t>{32, 32}, {32, 48}}) {
        for (const std::size_t particleCount : {100U, 200U, 400U}) {
            cyberfish::PicFlipFluid fluid{{width, height, 180.0F, 0.92F, particleCount}};
            for (std::size_t index = 0; index < particleCount; ++index) {
                const float x = 3.0F + static_cast<float>(index % (width - 6));
                const float y = 3.0F + static_cast<float>((index / (width - 6)) % (height - 6));
                (void)fluid.addParticle({x, y}, {0.5F, 0.0F});
            }
            const auto start = std::chrono::steady_clock::now();
            for (int step = 0; step < steps; ++step) fluid.step(1.0 / 60.0);
            const auto end = std::chrono::steady_clock::now();
            const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
            std::cout << width << 'x' << height << ',' << particleCount << ',' << steps << ','
                      << std::fixed << std::setprecision(3) << static_cast<double>(elapsed) / 1000.0 << ','
                      << static_cast<double>(elapsed) / steps << ',' << fluid.memoryBytes() << '\n';
        }
    }
}
