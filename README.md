# cpp17-simhash-ringbuf

[![CI](https://github.com/kleitonbernardino-lab/cpp17-simhash-ringbuf/actions/workflows/ci.yml/badge.svg)](https://github.com/kleitonbernardino-lab/cpp17-simhash-ringbuf/actions/workflows/ci.yml)
[![License: Apache-2.0](https://img.shields.io/badge/License-Apache--2.0-blue.svg)](LICENSE)

> **Zero-dependency C++17 lock-free SPSC ring buffer and deterministic 64-bit Charikar SimHash near-duplicate window filter.**

---

## 1. What Problem This Solves

High-rate telemetry ingestion and stream-deduplication pipelines frequently suffer from two avoidable bottlenecks:
1. **Mutex & Heap Contention:** Locking queues and per-message heap allocations stall producer threads under burst traffic.
2. **Non-Deterministic Near-Duplicate Filtering:** Process-randomized `std::hash` seeds break cross-process replay when sketching text or telemetry frames.

`cpp17-simhash-ringbuf` provides two standalone, strict-warning (`-Wall -Wextra -Wpedantic -Werror` on `g++` and `clang++`) C++17 primitives with zero external dependencies:
- **`SpscRingBuffer<T>` (`include/simhash_ringbuf/spsc_ring_buffer.hpp`)**: Power-of-two bounded Single-Producer / Single-Consumer lock-free queue using `std::memory_order_acquire` / `std::memory_order_release` indices and `alignas(64)` cache-line padding to eliminate false sharing and post-construction heap allocations.
- **`compute_simhash64` & `NearDuplicateWindow` (`include/simhash_ringbuf/simhash64.hpp`)**: Deterministic 64-bit Charikar cosine-similarity fingerprinting built on FNV-1a + SplitMix64 avalanche token hashing, hardware popcount Hamming distance (`hamming_distance64`), and a fixed-capacity sliding near-duplicate window.

---

## 2. Build, Test & Benchmark

```bash
git clone https://github.com/kleitonbernardino-lab/cpp17-simhash-ringbuf.git
cd cpp17-simhash-ringbuf
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure -V
./build/benchmark_simhash_ringbuf
```

---

## 3. Verification & Measured Performance

Verified in GitHub Actions CI across both **`g++`** and **`clang++`** (`-std=c++17 -O3 -Wall -Wextra -Wpedantic -Werror`):
- **1 CTest target executing 5 deterministic & multithreaded test suites (31 always-active `REQUIRE()` runtime checks):**
  - Power-of-two capacity invariant validation.
  - Wrap-around FIFO ordering and full/empty boundary safety.
  - Multithreaded 2-thread producer/consumer `200,000`-item exact order & Gauss checksum (`20,000,100,000`) verification.
  - Cross-run 64-bit SimHash determinism and near-vs-disjoint Hamming separation.
  - Fixed-window near-duplicate detection and ring eviction.
- **Reproducible Host Benchmark (`g++ -std=c++17 -O3`, Intel Core i5-10400F, single core):**
  - `SPSC RingBuffer` (`2,000,000` `uint64_t` push+pop pairs, capacity `4,096`): **`336.02 Mops/s`** (`~2.98 ns` per push+pop pair).
  - `SimHash64` (`200,000` 10-token ASCII telemetry records): **`1,159.75 ns/doc`** (`0.86 Mdocs/s`).

---

## 4. Minimal Usage Example

```cpp
#include "simhash_ringbuf/simhash64.hpp"
#include "simhash_ringbuf/spsc_ring_buffer.hpp"
#include <cstdint>
#include <iostream>

int main() {
    simhash_ringbuf::SpscRingBuffer<uint64_t> queue(1024);
    simhash_ringbuf::NearDuplicateWindow dedup(256, 6);

    const uint64_t fp = simhash_ringbuf::compute_text_simhash64(
        "sensor frame torque limit nominal trajectory horizon step"
    );
    if (!dedup.observe_is_duplicate(fp)) {
        queue.try_push(fp);
    }

    uint64_t out = 0;
    if (queue.try_pop(out)) {
        std::cout << "Forwarded unique SimHash64: 0x" << std::hex << out << "\n";
    }
    return 0;
}
```

---

## 5. License

Licensed under the Apache License, Version 2.0. See [LICENSE](LICENSE) for details.
