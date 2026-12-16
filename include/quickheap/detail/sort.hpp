#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

#if defined(__AVX2__) && !defined(QUICKHEAP_FORCE_SCALAR)
#include <immintrin.h>
#endif

namespace quickheap::detail {

// Mirrors core::slice::sort::shared::smallsort::insertion_sort_shift_left.
template <class T, class Less>
void insertion_sort_shift_left(T* v, std::size_t len, std::size_t offset, Less is_less) noexcept {
    assert(offset != 0 && offset <= len);
    for (auto* tail = v + offset; tail != v + len; ++tail) {
        auto* sift = tail - 1;
        if (!is_less(*tail, *sift)) {
            continue;
        }
        const T tmp = *tail;
        auto* gap = tail;
        while (true) {
            *gap = *sift;
            gap = sift;
            if (sift == v) {
                break;
            }
            --sift;
            if (!is_less(tmp, *sift)) {
                break;
            }
        }
        *gap = tmp;
    }
}

// Mirrors `slice::sort_unstable_by` for the lengths quickheap sorts (at most 20, where std
// always runs insertion sort).
template <class T, class Less>
void sort_unstable_small(T* v, std::size_t len, Less is_less) noexcept {
    assert(len <= 20);
    if (len < 2) {
        return;
    }
    insertion_sort_shift_left(v, len, 1, is_less);
}

// Mirrors `slice::partition_point`, built on std's branchless `binary_search_by`.
template <class T, class Pred>
std::size_t partition_point(const T* v, std::size_t len, Pred pred) noexcept {
    if (len == 0) {
        return 0;
    }
    std::size_t size = len;
    std::size_t base = 0;
    while (size > 1) {
        const auto half = size / 2;
        const auto mid = base + half;
        base = pred(v[mid]) ? mid : base;
        size -= half;
    }
    return base + static_cast<std::size_t>(pred(v[base]));
}

// Bitonic network over 16 slots as (i, j, up) compare-exchanges in stage order;
// `up` means slot i receives the larger key. Spelling the network out as a
// constant table lets the compiler emit it as straight-line code: the nested
// loop form compiled to about twice the instructions of the same Rust source.
struct BitonicCx {
    unsigned char i, j;
    bool up;
};

inline constexpr auto bitonic16 = [] {
    std::array<BitonicCx, 80> net{};
    std::size_t k = 0;
    for (unsigned width = 2; width <= 16; width *= 2) {
        for (unsigned distance = width / 2; distance != 0; distance /= 2) {
            for (unsigned i = 0; i < 16; ++i) {
                if (const unsigned j = i ^ distance; j > i) {
                    net[k++] = {static_cast<unsigned char>(i), static_cast<unsigned char>(j),
                                (i & width) == 0};
                }
            }
        }
    }
    return net;
}();

template <std::size_t K, class T>
[[gnu::always_inline]] inline void bitonic16_cx(std::array<T, 16>& v) noexcept {
    constexpr BitonicCx cx = bitonic16[K];
    const T a = v[cx.i];
    const T b = v[cx.j];
    const T hi = a < b ? b : a;
    const T lo = a < b ? a : b;
    v[cx.i] = cx.up ? hi : lo;
    v[cx.j] = cx.up ? lo : hi;
}

template <class T, std::size_t... K>
[[gnu::always_inline]] inline void bitonic16_apply(std::array<T, 16>& v,
                                                   std::index_sequence<K...>) noexcept {
    (bitonic16_cx<K>(v), ...);
}

#if defined(__AVX2__) && !defined(QUICKHEAP_FORCE_SCALAR)
// The same network on two 8-lane registers for 32-bit keys. Each stage pairs
// lane i with lane i ^ distance and keeps the max where the pair's direction
// says so. Masked loads and stores touch only layer[0..n); the other slots hold
// the type's minimum, which sorts last.
template <class T> struct Bitonic16x32 {
    static_assert(sizeof(T) == 4 && std::is_integral_v<T>);

    // Standard C++20 has no SIMD min/max; std::simd arrives in C++26.
    // NOLINTBEGIN(portability-simd-intrinsics)
    static __m256i min(__m256i a, __m256i b) noexcept {
        if constexpr (std::is_signed_v<T>)
            return _mm256_min_epi32(a, b);
        else
            return _mm256_min_epu32(a, b);
    }
    static __m256i max(__m256i a, __m256i b) noexcept {
        if constexpr (std::is_signed_v<T>)
            return _mm256_max_epi32(a, b);
        else
            return _mm256_max_epu32(a, b);
    }
    // NOLINTEND(portability-simd-intrinsics)
    template <unsigned Distance> static __m256i partner(__m256i a) noexcept {
        if constexpr (Distance == 1)
            return _mm256_shuffle_epi32(a, 0xB1);
        else if constexpr (Distance == 2)
            return _mm256_shuffle_epi32(a, 0x4E);
        else
            return _mm256_permute2x128_si256(a, a, 0x01);
    }
    // Lane l of register r keeps the max in stage (Width, Distance).
    template <unsigned Width, unsigned Distance> static __m256i keep_max(unsigned r) noexcept {
        alignas(32) std::int32_t m[8];
        for (unsigned l = 0; l < 8; ++l) {
            const unsigned i = r * 8 + l;
            m[l] = ((i & Distance) == 0) == ((i & Width) == 0) ? -1 : 0;
        }
        return _mm256_load_si256(reinterpret_cast<const __m256i*>(m));
    }
    template <unsigned Width, unsigned Distance>
    static void stage(__m256i& a, __m256i& b) noexcept {
        __m256i pa, pb;
        if constexpr (Distance == 8) {
            pa = b;
            pb = a;
        } else {
            pa = partner<Distance>(a);
            pb = partner<Distance>(b);
        }
        a = _mm256_blendv_epi8(min(a, pa), max(a, pa), keep_max<Width, Distance>(0));
        b = _mm256_blendv_epi8(min(b, pb), max(b, pb), keep_max<Width, Distance>(1));
    }
    static void sort(T* layer, std::size_t n) noexcept {
        auto* p = reinterpret_cast<int*>(layer);
        const __m256i count = _mm256_set1_epi32(static_cast<int>(n));
        const __m256i ma = _mm256_cmpgt_epi32(count, _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));
        const __m256i mb =
            _mm256_cmpgt_epi32(count, _mm256_setr_epi32(8, 9, 10, 11, 12, 13, 14, 15));
        const __m256i lowest =
            _mm256_set1_epi32(static_cast<int>(std::numeric_limits<T>::lowest()));
        __m256i a = _mm256_blendv_epi8(lowest, _mm256_maskload_epi32(p, ma), ma);
        __m256i b = _mm256_blendv_epi8(lowest, _mm256_maskload_epi32(p + 8, mb), mb);
        stage<2, 1>(a, b);
        stage<4, 2>(a, b);
        stage<4, 1>(a, b);
        stage<8, 4>(a, b);
        stage<8, 2>(a, b);
        stage<8, 1>(a, b);
        stage<16, 8>(a, b);
        stage<16, 4>(a, b);
        stage<16, 2>(a, b);
        stage<16, 1>(a, b);
        _mm256_maskstore_epi32(p, ma, a);
        _mm256_maskstore_epi32(p + 8, mb, b);
    }
};
#endif

template <class T>
[[gnu::noinline]] void sort_terminal_descending(T* layer, std::size_t n) noexcept {
    constexpr std::size_t W = 16;
    assert(n <= W);
    if (n <= 8) {
        for (std::size_t i = 1; i < n; ++i) {
            const T t = layer[i];
            std::size_t pos = i;
            while (pos != 0 && layer[pos - 1] < t) {
                layer[pos] = layer[pos - 1];
                --pos;
            }
            layer[pos] = t;
        }
        return;
    }
#if defined(__AVX2__) && !defined(QUICKHEAP_FORCE_SCALAR)
    if constexpr (sizeof(T) == 4 && std::is_integral_v<T>) {
        Bitonic16x32<T>::sort(layer, n);
        return;
    }
#endif
    std::array<T, W> v;
    v.fill(std::numeric_limits<T>::lowest());
    std::copy_n(layer, n, v.data());
    bitonic16_apply(v, std::make_index_sequence<bitonic16.size()>{});
    std::copy_n(v.data(), n, layer);
}

}
