#include "simhash_ringbuf/simhash64.hpp"

#include <array>
#include <cctype>
#include <stdexcept>

namespace simhash_ringbuf {

namespace {

inline uint64_t splitmix64_avalanche(uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

}  // namespace

uint64_t hash_token_splitmix64(std::string_view token, uint64_t seed) noexcept {
    uint64_t fnv = 14695981039346656037ULL ^ seed;
    for (unsigned char ch : token) {
        fnv ^= static_cast<uint64_t>(ch);
        fnv *= 1099511628211ULL;
    }
    return splitmix64_avalanche(fnv);
}

uint64_t compute_simhash64(const std::vector<WeightedToken>& features, uint64_t seed) noexcept {
    if (features.empty()) {
        return 0ULL;
    }

    std::array<std::int64_t, 64> accum{};
    accum.fill(0);

    for (const auto& feat : features) {
        if (feat.token.empty() || feat.weight == 0) {
            continue;
        }
        const uint64_t h = hash_token_splitmix64(feat.token, seed);
        const std::int64_t w = static_cast<std::int64_t>(feat.weight);
        for (std::size_t bit = 0; bit < 64; ++bit) {
            if ((h >> bit) & 1ULL) {
                accum[bit] += w;
            } else {
                accum[bit] -= w;
            }
        }
    }

    uint64_t sketch = 0ULL;
    for (std::size_t bit = 0; bit < 64; ++bit) {
        if (accum[bit] > 0) {
            sketch |= (1ULL << bit);
        }
    }
    return sketch;
}

uint64_t compute_text_simhash64(std::string_view ascii_text, uint64_t seed) {
    std::vector<WeightedToken> tokens;
    tokens.reserve(32);

    std::size_t i = 0;
    const std::size_t n = ascii_text.size();
    while (i < n) {
        while (i < n && !std::isalnum(static_cast<unsigned char>(ascii_text[i])) && ascii_text[i] != '_') {
            ++i;
        }
        const std::size_t start = i;
        while (i < n && (std::isalnum(static_cast<unsigned char>(ascii_text[i])) || ascii_text[i] == '_')) {
            ++i;
        }
        if (i > start) {
            tokens.push_back(WeightedToken{ascii_text.substr(start, i - start), 1});
        }
    }
    return compute_simhash64(tokens, seed);
}

unsigned int hamming_distance64(uint64_t a, uint64_t b) noexcept {
    uint64_t x = a ^ b;
#if defined(__GNUC__) || defined(__clang__)
    return static_cast<unsigned int>(__builtin_popcountll(x));
#else
    unsigned int count = 0;
    while (x != 0ULL) {
        x &= (x - 1ULL);
        ++count;
    }
    return count;
#endif
}

NearDuplicateWindow::NearDuplicateWindow(std::size_t window_size, unsigned int max_hamming_distance)
    : ring_(window_size, 0ULL), max_hamming_(max_hamming_distance) {
    if (window_size == 0) {
        throw std::invalid_argument("NearDuplicateWindow window_size must be >= 1");
    }
    if (max_hamming_distance > 64U) {
        throw std::invalid_argument("NearDuplicateWindow max_hamming_distance must be <= 64");
    }
}

bool NearDuplicateWindow::observe_is_duplicate(uint64_t fingerprint) noexcept {
    for (std::size_t i = 0; i < count_; ++i) {
        if (hamming_distance64(ring_[i], fingerprint) <= max_hamming_) {
            return true;
        }
    }
    ring_[cursor_] = fingerprint;
    cursor_ = (cursor_ + 1) % ring_.size();
    if (count_ < ring_.size()) {
        ++count_;
    }
    return false;
}

}  // namespace simhash_ringbuf
