#pragma once
#include "cyberfish/living_tank.hpp"
namespace cyberfish::tour {
struct Reading {
    std::uint64_t tick,consumed,recycled,produced;
    std::array<unsigned,eco::NutrientCycle::Count> stock;
    unsigned total, feeding;
    float light, oxygen, phase, hunger;
    unsigned population,fish,shrimp,snails,fleas,scuds,juveniles;
    std::uint64_t births,deaths,catches,shredded;
};
void holdTime(bool paused);
Reading creekReading();
#ifndef ARDUINO
std::uint64_t previewTick(bool sea);
#endif
void daylight(bool on);
unsigned currentScene();
bool rotating();
}
