#include "simhash_ringbuf/simhash64.hpp"
#include "simhash_ringbuf/spsc_ring_buffer.hpp"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

using namespace simhash_ringbuf;

namespace {

int g_checks_run = 0;

// Always-active test assertion macro (never stripped by -DNDEBUG in Release builds).
#define REQUIRE(cond)                                                                      \
    do {                                                                                   \
        ++g_checks_run;                                                                    \
        if (!(cond)) {                                                                     \
            std::cerr << "FAIL at " << __FILE__ << ":" << __LINE__ << ": " << #cond << "\n"; \
            std::exit(1);                                                                  \
        }                                                                                  \
    } while (0)

void test_power_of_two_validation() {
    bool threw_zero = false;
    bool threw_non_pow2 = false;
    try {
        SpscRingBuffer<int> bad0(0);
    } catch (const std::invalid_argument&) {
        threw_zero = true;
    }
    try {
        SpscRingBuffer<int> bad6(6);
    } catch (const std::invalid_argument&) {
        threw_non_pow2 = true;
    }
    REQUIRE(threw_zero && threw_non_pow2);

    SpscRingBuffer<int> ok8(8);
    REQUIRE(ok8.raw_capacity() == 8);
    REQUIRE(ok8.usable_capacity() == 7);
    REQUIRE(ok8.empty());
}

void test_fifo_wraparound_and_bounds() {
    SpscRingBuffer<uint64_t> ring(4);  // usable capacity = 3
    REQUIRE(ring.try_push(10ULL));
    REQUIRE(ring.try_push(20ULL));
    REQUIRE(ring.try_push(30ULL));
    REQUIRE(!ring.try_push(40ULL));  // full
    REQUIRE(ring.size_approx() == 3);

    uint64_t out = 0;
    REQUIRE(ring.try_pop(out) && out == 10ULL);
    REQUIRE(ring.try_push(40ULL));  // wraps around cleanly
    REQUIRE(ring.try_pop(out) && out == 20ULL);
    REQUIRE(ring.try_pop(out) && out == 30ULL);
    REQUIRE(ring.try_pop(out) && out == 40ULL);
    REQUIRE(!ring.try_pop(out));  // empty
    REQUIRE(ring.empty());
}

void test_multithreaded_spsc_integrity() {
    constexpr uint64_t kTotalItems = 200000ULL;
    SpscRingBuffer<uint64_t> ring(1024);
    std::atomic<uint64_t> consumer_sum{0};
    std::atomic<bool> order_ok{true};

    std::thread producer([&]() {
        for (uint64_t i = 1; i <= kTotalItems; ++i) {
            while (!ring.try_push(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::thread consumer([&]() {
        uint64_t expected = 1;
        uint64_t sum = 0;
        while (expected <= kTotalItems) {
            uint64_t val = 0;
            if (ring.try_pop(val)) {
                if (val != expected) {
                    order_ok.store(false, std::memory_order_relaxed);
                }
                sum += val;
                ++expected;
            } else {
                std::this_thread::yield();
            }
        }
        consumer_sum.store(sum, std::memory_order_release);
    });

    producer.join();
    consumer.join();

    const uint64_t expected_sum = (kTotalItems * (kTotalItems + 1ULL)) / 2ULL;
    REQUIRE(order_ok.load());
    REQUIRE(consumer_sum.load() == expected_sum);
    REQUIRE(ring.empty());
}

void test_simhash_determinism_and_similarity() {
    const std::string doc_a =
        "quantum error mitigation pulse schedule calibration transmon leakage validation";
    const std::string doc_a_near =
        "quantum error mitigation pulse schedule calibration transmon leakage verification";
    const std::string doc_b_disjoint =
        "postgresql btree vacuum index page checkpoint wal replication buffer";

    const uint64_t ha1 = compute_text_simhash64(doc_a);
    const uint64_t ha2 = compute_text_simhash64(doc_a);
    const uint64_t ha_near = compute_text_simhash64(doc_a_near);
    const uint64_t hb = compute_text_simhash64(doc_b_disjoint);

    REQUIRE(ha1 != 0ULL);
    REQUIRE(ha1 == ha2);
    REQUIRE(hamming_distance64(ha1, ha2) == 0U);

    const unsigned int dist_near = hamming_distance64(ha1, ha_near);
    const unsigned int dist_far = hamming_distance64(ha1, hb);
    REQUIRE(dist_near <= 10U);
    REQUIRE(dist_far > dist_near + 8U);
}

void test_near_duplicate_sliding_window() {
    NearDuplicateWindow win(3, 8U);
    const uint64_t h1 = compute_text_simhash64(
        "control barrier function lyapunov riccati trajectory state feedback safety margin horizon torque solver limit nominal step");
    const uint64_t h1_near = compute_text_simhash64(
        "control barrier function lyapunov riccati trajectory state feedback safety margin horizon torque solver limit nominal frame");
    const uint64_t h2 = compute_text_simhash64(
        "solana ed25519 jcs canonical json receipt verifier mainnet account mint authority freeze liquidity pool snapshot");
    const uint64_t h3 = compute_text_simhash64(
        "mujoco analytical contact normal jacobian capsule box voronoi facet projection mollified spline spatial chain rule");
    const uint64_t h4 = compute_text_simhash64(
        "postgresql btree vacuum page checkpoint wal archive replication tablespace buffer toast deadlock isolation tuple");

    REQUIRE(!win.observe_is_duplicate(h1));
    REQUIRE(win.observe_is_duplicate(h1_near));  // 15/16 shared tokens caught within Hamming <= 8
    REQUIRE(!win.observe_is_duplicate(h2));
    REQUIRE(!win.observe_is_duplicate(h3));
    REQUIRE(win.count() == 3);

    // Evicts h1 once window of 3 rolls over
    REQUIRE(!win.observe_is_duplicate(h4));
    REQUIRE(!win.observe_is_duplicate(h1));
}

}  // namespace

int main() {
    test_power_of_two_validation();
    test_fifo_wraparound_and_bounds();
    test_multithreaded_spsc_integrity();
    test_simhash_determinism_and_similarity();
    test_near_duplicate_sliding_window();
    std::cout << "ALL 5 C++17 TEST SUITES PASSED (" << g_checks_run << " runtime checks executed)\n";
    return 0;
}
