#pragma once

#include "cyberfish/world.hpp"

#include <cstdint>
#include "cyberfish/array_view.hpp"
#include "cyberfish/scene_actors.hpp"

namespace cyberfish::esp {
inline constexpr int width = 240;
inline constexpr int height = 240;
inline constexpr int rowsPerTransfer = 12;
inline constexpr int pixelCount = width * height;

inline SimulationConfig displayConfig(Habitat habitat = Habitat::Classic) {
    SimulationConfig config;
    config.fishCount = 9;
    config.maxAmbientParticles = 48;
    config.flowColumns = 16;
    config.flowRows = 16;
    config.effectCeiling = EffectQuality::Low;
    config.habitat = habitat;
    return config;
}

// Native-endian RGB565. The panel adapter owns SPI byte order and buffer lifetime.
bool renderRows(ArrayView<std::uint16_t> buffer, int firstRow, int rowCount,
                const SimulationWorld& world) noexcept;
bool renderActorsRows(ArrayView<std::uint16_t> buffer,int firstRow,int rowCount,
                     const SimulationWorld& background,const SceneActors& actors,float time) noexcept;
inline bool render(ArrayView<std::uint16_t> buffer, const SimulationWorld& world) noexcept {
    return renderRows(buffer, 0, height, world);
}
}
