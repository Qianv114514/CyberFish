#include "cyberfish/world.hpp"
#include "test_harness.hpp"

#include <cmath>

using namespace cyberfish;

TEST(environment_blends_four_stages_and_wraps_continuously) {
    EnvironmentClock clock{8.0, 0.0};
    CHECK(clock.sample().stage == DayStage::Dawn);
    const auto dawn = clock.sample().ambient;
    clock.advance(1.0);
    CHECK(clock.sample().ambient > dawn);
    clock.advance(1.0);
    CHECK(clock.sample().stage == DayStage::Day);
    clock.advance(2.0);
    CHECK(clock.sample().stage == DayStage::Dusk);
    clock.advance(2.0);
    CHECK(clock.sample().stage == DayStage::Night);
    clock.advance(1.999);
    CHECK(std::abs(clock.sample().ambient - dawn) < .001F);
    clock.advance(.002);
    CHECK(clock.sample().phase < .001);
}

TEST(environment_lock_and_reset_are_repeatable) {
    SimulationWorld one, two;
    one.environment().lockPhase(.75);
    const auto night = one.environment().sample();
    one.advance(.1);
    CHECK(one.environment().sample().phase == night.phase);
    one.environment().resume();
    one.advance(.1);
    CHECK(one.environment().sample().phase > night.phase);
    one.reset();
    for (int tick = 0; tick < 12; ++tick) one.advance(1.0 / 60.0);
    two.advance(.1);
    two.advance(.1);
    CHECK(one.environment().sample().phase == two.environment().sample().phase);
    CHECK(one.flow().sample({100, 100}).x == two.flow().sample({100, 100}).x);
}

TEST(ambient_replenishes_within_budget_and_keeps_feeding_functional) {
    SimulationConfig settings;
    settings.maxAmbientParticles = 12;
    settings.effectCeiling = EffectQuality::Low;
    SimulationWorld world{settings};
    world.setQuality(EffectQuality::High);
    CHECK(world.quality() == EffectQuality::Low);
    bool sawBubble = false;
    bool sawSilt = false;
    for (int i = 0; i < 300; ++i) {
        world.advance(.1);
        CHECK(world.particles().activeCount() <= 12U);
        for (const auto& p : world.particles().particles()) {
            if (!p.active) continue;
            CHECK(p.position.isFinite());
            if (i < 200) continue;
            sawBubble |= p.kind == ParticleKind::Bubble;
            sawSilt |= p.kind == ParticleKind::Silt;
        }
    }
    CHECK(sawBubble && sawSilt);
    CHECK(world.tryFeed({120, 14}));
    CHECK(world.food().activeCount() > 0U);
}
