#include "simhash_ringbuf/simhash64.hpp"
#include "simhash_ringbuf/spsc_ring_buffer.hpp"

#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string_view>

using namespace simhash_ringbuf;

int main() {
    // 1. Single-thread SPSC ring buffer push+pop throughput (2,000,000 ops)
    constexpr std::size_t kRingOps = 2000000;
    SpscRingBuffer<uint64_t> ring(4096);
    uint64_t sink = 0;

    const auto t0 = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < kRingOps; ++i) {
        ring.try_push(static_cast<uint64_t>(i));
        uint64_t v = 0;
        ring.try_pop(v);
        sink ^= v;
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double ring_sec = std::chrono::duration<double>(t1 - t0).count();
    const double ring_mops = (static_cast<double>(kRingOps) / ring_sec) / 1e6;

    // 2. 64-bit SimHash fingerprinting throughput (200,000 10-token records)
    constexpr std::size_t kHashDocs = 200000;
    constexpr std::string_view sample =
        "deterministic telemetry packet sequence latency bound control loop checksum frame";
    uint64_t hash_sink = 0;

    const auto h0 = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < kHashDocs; ++i) {
        hash_sink ^= compute_text_simhash64(sample, static_cast<uint64_t>(i));
    }
    const auto h1 = std::chrono::steady_clock::now();
    const double hash_sec = std::chrono::duration<double>(h1 - h0).count();
    const double ns_per_doc = (hash_sec * 1e9) / static_cast<double>(kHashDocs);
    const double docs_per_sec = static_cast<double>(kHashDocs) / hash_sec;

    std::cout << std::fixed << std::setprecision(2)
              << "SPSC RingBuffer (push+pop pairs): " << ring_mops << " Mops/s (guard=" << sink << ")\n"
              << "SimHash64 (10-token ASCII doc):   " << ns_per_doc << " ns/doc ("
              << (docs_per_sec / 1e6) << " Mdocs/s, guard=" << hash_sink << ")\n";
    return 0;
}
