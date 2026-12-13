#include "test_harness.hpp"
#include "esp_aquarium.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <numeric>
#include <vector>

using namespace cyberfish;

TEST(esp_display_bands_match_full_rgb565_frame) {
    SimulationWorld world(esp::displayConfig());
    CHECK(world.tryFeed({110,8}));
    world.disturb({110,70},{10,-20},25);
    world.advance(0.1);
    std::vector<std::uint16_t> full(esp::pixelCount), bands(esp::pixelCount);
    CHECK(esp::render(full,world));
    for (int y = 0; y < esp::height; y += esp::rowsPerTransfer) {
        const ArrayView<std::uint16_t> strip(bands.data() + y * esp::width,
                                            esp::rowsPerTransfer * esp::width);
        CHECK(esp::renderRows(strip,y,esp::rowsPerTransfer,world));
    }
    CHECK(full == bands);
}

TEST(esp_display_rejects_invalid_bands_without_writing) {
    SimulationWorld world(esp::displayConfig());
    std::array<std::uint16_t,esp::width> row{};
    row.fill(1234);
    CHECK(!esp::renderRows(row,-1,1,world));
    CHECK(!esp::renderRows(row,esp::height-1,2,world));
    CHECK(!esp::renderRows(row,0,0,world));
    CHECK(!esp::renderRows(row,0,2,world));
    CHECK(std::all_of(row.begin(),row.end(),[](auto color) { return color == 1234; }));
}

TEST(esp_display_fish_and_water_change_after_tick) {
    SimulationWorld world(esp::displayConfig());
    std::vector<std::uint16_t> before(esp::pixelCount), after(esp::pixelCount);
    CHECK(esp::render(before,world));
    for (int i=0;i<30;++i) world.advance(1.0/60.0);
    CHECK(esp::render(after,world));
    int changed = 0;
    for (int y=18;y<205;++y)
        for (int x=24;x<esp::width-24;++x)
            if (before[y*esp::width+x] != after[y*esp::width+x]) ++changed;
    CHECK(changed > 200);
}

TEST(esp_frame_pacing_preserves_fixed_step_feeding_and_flow) {
    SimulationWorld fast(esp::displayConfig()), slow(esp::displayConfig());
    for (auto* world : {&fast, &slow}) {
        world->setTilt({0.08F, -0.015F});
        CHECK(world->tryFeed({120, 8}));
    }
    for (int i = 0; i < 60; ++i) fast.advance(1.0 / 60.0);
    for (int i = 0; i < 20; ++i) slow.advance(1.0 / 20.0);
    CHECK(fast.tickCount() == 60 && slow.tickCount() == 60);
    CHECK(fast.food().activeCount() == slow.food().activeCount());
    CHECK(fast.flow().sample({120, 120}).x == slow.flow().sample({120, 120}).x);
    std::vector<std::uint16_t> first(esp::pixelCount), second(esp::pixelCount);
    CHECK(esp::render(first, fast));
    CHECK(esp::render(second, slow));
    CHECK(first == second);
}

TEST(esp_night_tone_is_bounded_and_band_independent) {
    SimulationWorld world(esp::displayConfig());
    CHECK(world.flow().cellCount() == 16U * 16U);
    CHECK(world.quality() == EffectQuality::Low);
    world.setQuality(EffectQuality::High);
    CHECK(world.quality() == EffectQuality::Low);
    std::vector<std::uint16_t> day(esp::pixelCount), night(esp::pixelCount);
    world.environment().lockPhase(.25);
    CHECK(esp::render(day, world));
    world.environment().lockPhase(.75);
    CHECK(esp::render(night, world));
    const auto changed = std::inner_product(day.begin(), day.end(), night.begin(), 0,
                                            std::plus<>(), std::not_equal_to<>());
    CHECK(changed > esp::pixelCount / 2);
    constexpr auto bandSize = esp::rowsPerTransfer * esp::width;
    std::array<std::uint16_t, bandSize + 2> band{};
    band.front() = band.back() = 0x1234;
    for (int y = 0; y < esp::height; y += esp::rowsPerTransfer) {
        CHECK(esp::renderRows({band.data() + 1, bandSize}, y, esp::rowsPerTransfer, world));
        CHECK(band.front() == 0x1234 && band.back() == 0x1234);
        CHECK(std::equal(band.begin() + 1, band.end() - 1, night.begin() + y * esp::width));
    }
}
