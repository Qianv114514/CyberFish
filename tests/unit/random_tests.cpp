#include "cyberfish/random.hpp"
#include "test_harness.hpp"

TEST(random_generator_repeats_sequence_for_same_seed) {
    cyberfish::Random first{0xC0FFEEU};
    cyberfish::Random second{0xC0FFEEU};
    for (int index = 0; index < 32; ++index) CHECK(first.nextU32() == second.nextU32());
}

TEST(random_generator_float_stays_in_requested_range) {
    cyberfish::Random random{7U};
    for (int index = 0; index < 100; ++index) {
        const float value = random.range(-2.0F, 3.0F);
        CHECK(value >= -2.0F);
        CHECK(value < 3.0F);
    }
}
