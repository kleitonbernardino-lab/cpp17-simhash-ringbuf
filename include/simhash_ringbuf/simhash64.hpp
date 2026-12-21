#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace simhash_ringbuf {

struct WeightedToken {
    std::string_view token;
    std::int32_t weight{1};
};

uint64_t hash_token_splitmix64(std::string_view token, uint64_t seed = 0x9E3779B97F4A7C15ULL) noexcept;

uint64_t compute_simhash64(const std::vector<WeightedToken>& features, uint64_t seed = 0x9E3779B97F4A7C15ULL) noexcept;

uint64_t compute_text_simhash64(std::string_view ascii_text, uint64_t seed = 0x9E3779B97F4A7C15ULL);

unsigned int hamming_distance64(uint64_t a, uint64_t b) noexcept;

/**
 * Fixed-capacity sliding fingerprint window detecting near-duplicates within
 * a configurable 64-bit Hamming threshold without heap allocations on insert.
 */
class NearDuplicateWindow {
public:
    explicit NearDuplicateWindow(std::size_t window_size, unsigned int max_hamming_distance);

    bool observe_is_duplicate(uint64_t fingerprint) noexcept;

    std::size_t count() const noexcept { return count_; }
    std::size_t capacity() const noexcept { return ring_.size(); }

private:
    std::vector<uint64_t> ring_;
    std::size_t cursor_{0};
    std::size_t count_{0};
    unsigned int max_hamming_;
};

}  // namespace simhash_ringbuf
