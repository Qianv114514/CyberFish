#include "cyberfish/math.hpp"

#include <cmath>

#include "test_harness.hpp"

TEST(vector_addition_combines_components) {
    const cyberfish::Vec2 result = cyberfish::Vec2{2.0F, -1.0F} + cyberfish::Vec2{3.0F, 4.0F};
    CHECK(result.x == 5.0F);
    CHECK(result.y == 3.0F);
}

TEST(vector_limit_respects_maximum_length) {
    const cyberfish::Vec2 result = cyberfish::Vec2{3.0F, 4.0F}.limited(2.0F);
    CHECK(std::abs(result.length() - 2.0F) < 0.0001F);
}
