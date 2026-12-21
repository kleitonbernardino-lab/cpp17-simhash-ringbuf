#pragma once

#include <atomic>
#include <cstddef>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace simhash_ringbuf {

inline constexpr bool is_power_of_two(std::size_t n) noexcept {
    return (n >= 2) && ((n & (n - 1)) == 0);
}

/**
 * Bounded lock-free Single-Producer / Single-Consumer (SPSC) ring buffer
 * with acquire/release atomic indices and cache-line padding to prevent
 * false sharing between producer and consumer cores.
 */
template <typename T>
class SpscRingBuffer {
    static_assert(std::is_default_constructible_v<T>, "T must be default constructible");
    static_assert(std::is_move_assignable_v<T> || std::is_copy_assignable_v<T>, "T must be assignable");

public:
    explicit SpscRingBuffer(std::size_t capacity_pow2)
        : capacity_(capacity_pow2),
          mask_(capacity_pow2 - 1),
          storage_(capacity_pow2) {
        if (!is_power_of_two(capacity_pow2)) {
            throw std::invalid_argument("SpscRingBuffer capacity must be a power of two >= 2");
        }
    }

    SpscRingBuffer(const SpscRingBuffer&) = delete;
    SpscRingBuffer& operator=(const SpscRingBuffer&) = delete;

    std::size_t usable_capacity() const noexcept {
        return capacity_ - 1;
    }

    std::size_t raw_capacity() const noexcept {
        return capacity_;
    }

    bool try_push(const T& item) noexcept(std::is_nothrow_copy_assignable_v<T>) {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t next = (head + 1) & mask_;
        if (next == tail_.load(std::memory_order_acquire)) {
            return false;
        }
        storage_[head] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool try_push(T&& item) noexcept(std::is_nothrow_move_assignable_v<T>) {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        const std::size_t next = (head + 1) & mask_;
        if (next == tail_.load(std::memory_order_acquire)) {
            return false;
        }
        storage_[head] = std::move(item);
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool try_pop(T& out) noexcept(std::is_nothrow_move_assignable_v<T>) {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) {
            return false;
        }
        out = std::move(storage_[tail]);
        tail_.store((tail + 1) & mask_, std::memory_order_release);
        return true;
    }

    std::size_t size_approx() const noexcept {
        const std::size_t head = head_.load(std::memory_order_acquire);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        return (head - tail) & mask_;
    }

    bool empty() const noexcept {
        return size_approx() == 0;
    }

private:
    const std::size_t capacity_;
    const std::size_t mask_;
    std::vector<T> storage_;

    alignas(64) std::atomic<std::size_t> head_{0};
    alignas(64) std::atomic<std::size_t> tail_{0};
};

}  // namespace simhash_ringbuf
