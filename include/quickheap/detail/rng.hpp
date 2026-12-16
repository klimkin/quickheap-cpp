#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <thread>

namespace quickheap::detail {

// Mirrors `fastrand::Rng` from fastrand 2.5: WyRand with the v4.2 constants. Upstream
// pivot sampling makes a fresh generator per pick with `Rng::new()`, which forks the
// thread-local generator, and draws positions with `Rng::usize(..n)`.
class FastRng {
    std::uint64_t state_;

    // fastrand seeds the thread-local generator from a hash of the time and thread id.
    static std::uint64_t thread_seed() noexcept {
        auto x =
            static_cast<std::uint64_t>(
                std::chrono::steady_clock::now().time_since_epoch().count()) ^
            static_cast<std::uint64_t>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
        x += 0x9e3779b97f4a7c15;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9;
        x = (x ^ (x >> 27)) * 0x94d049bb133111eb;
        return x ^ (x >> 31);
    }

    static FastRng& thread_rng() noexcept {
        thread_local FastRng rng(thread_seed());
        return rng;
    }

  public:
    explicit FastRng(std::uint64_t seed) noexcept : state_(seed) {}

    // `Rng::new()`: a generator seeded with one draw from the thread-local one.
    static FastRng fork_thread_rng() noexcept { return FastRng(thread_rng().next_u64()); }

    std::uint64_t next_u64() noexcept {
        const std::uint64_t s = state_ + 0x2d358dccaa6c78a5;
        state_ = s;
        const auto t = static_cast<unsigned __int128>(s) * (s ^ 0x8bb84b93962eacc9);
        return static_cast<std::uint64_t>(t) ^ static_cast<std::uint64_t>(t >> 64);
    }

    // `Rng::usize(..n)` on 64-bit targets: Lemire's multiply-shift on one u64 draw.
    std::size_t below(std::size_t n) noexcept {
        const auto range = static_cast<std::uint64_t>(n);
        auto wide = static_cast<unsigned __int128>(next_u64()) * range;
        auto lo = static_cast<std::uint64_t>(wide);
        if (lo < range) {
            const std::uint64_t t = (0 - range) % range;
            while (lo < t) {
                wide = static_cast<unsigned __int128>(next_u64()) * range;
                lo = static_cast<std::uint64_t>(wide);
            }
        }
        return static_cast<std::size_t>(wide >> 64);
    }
};

}
