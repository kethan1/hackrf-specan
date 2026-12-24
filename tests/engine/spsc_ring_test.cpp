#include "engine/spsc_ring.hpp"

#include <catch2/catch_test_macros.hpp>
#include <thread>

using specan::SpscRing;

TEST_CASE("a full ring refuses new elements", "[ring]") {
    SpscRing<int> ring(4);
    for (int n = 0; n < 4; ++n) {
        CHECK(ring.try_push([n](int& slot) { slot = n; }));
    }
    CHECK_FALSE(ring.try_push([](int& slot) { slot = 99; }));

    REQUIRE(ring.front() != nullptr);
    CHECK(*ring.front() == 0);
    ring.pop();
    CHECK(ring.try_push([](int& slot) { slot = 4; }));
}

TEST_CASE("elements arrive once and in order", "[ring]") {
    constexpr int COUNT = 200'000;
    SpscRing<int> ring(64);

    std::thread producer([&ring] {
        for (int n = 0; n < COUNT;) {
            if (ring.try_push([n](int& slot) { slot = n; })) {
                ++n;
            } else {
                std::this_thread::yield();
            }
        }
    });

    int expected = 0;
    bool in_order = true;
    while (expected < COUNT) {
        if (const int* value = ring.front()) {
            in_order = in_order && *value == expected;
            ++expected;
            ring.pop();
        } else {
            std::this_thread::yield();
        }
    }
    producer.join();

    CHECK(in_order);
    CHECK(ring.front() == nullptr);
}
