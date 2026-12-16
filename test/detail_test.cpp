#include "quickheap/detail/simd.hpp"
#include "quickheap/detail/sort.hpp"
#include "quickheap/detail/vec.hpp"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <tuple>
#include <vector>

namespace {

namespace qd = quickheap::detail;

template <class T, class Backend> struct KeyBackend {
    using Key = T;
    using B = Backend;
};

template <class Backend>
using KeysOn = std::tuple<KeyBackend<std::int32_t, Backend>, KeyBackend<std::uint32_t, Backend>,
                          KeyBackend<std::int64_t, Backend>, KeyBackend<std::uint64_t, Backend>>;

using KeyBackends = decltype(std::tuple_cat(KeysOn<qd::DefaultBackend>{}, KeysOn<qd::Scalar>{}));

class SplitMix {
  public:
    std::uint64_t next() noexcept {
        auto z = state_ += 0x9e3779b97f4a7c15;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) * 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

  private:
    std::uint64_t state_ = 42;
};

template <class T> T mixed_key(SplitMix& rng) {
    const auto r = rng.next();
    switch (r % 8) {
    case 0:
        return std::numeric_limits<T>::lowest();
    case 1:
        return std::numeric_limits<T>::max();
    case 2:
    case 3:
    case 4:
        return static_cast<T>(r >> 59);
    default:
        return static_cast<T>(r >> 8);
    }
}

}

TEMPLATE_LIST_TEST_CASE("insert_descending keeps the layer sorted", "[detail]", KeyBackends) {
    using T = typename TestType::Key;
    using S = qd::Lanes<T, typename TestType::B>;
    SplitMix rng;
    for (std::size_t len = 0; len <= 32; ++len) {
        for (int round = 0; round < 300; ++round) {
            std::vector<T> keys(len);
            for (auto& key : keys) {
                key = round % 2 == 0 ? mixed_key<T>(rng) : static_cast<T>(rng.next() % 4);
            }
            std::sort(keys.begin(), keys.end(), std::greater<>{});
            const T e = len != 0 && round % 3 == 0 ? keys[rng.next() % len]
                        : round % 2 == 0           ? mixed_key<T>(rng)
                                                   : static_cast<T>(rng.next() % 4);
            auto expected = keys;
            expected.push_back(e);
            std::sort(expected.begin(), expected.end(), std::greater<>{});
            INFO("len " << len << " round " << round);

            // The whole-register kernel in an allocation of exactly the size it may touch.
            const auto padded = (len / S::L + 1) * S::L;
            std::vector<T> exact(padded);
            std::copy(keys.begin(), keys.end(), exact.begin());
            S::insert_shifted(exact.data(), len, e);
            REQUIRE(std::equal(expected.begin(), expected.end(), exact.begin()));

            auto layer = qd::Vec<T>::with_capacity(len);
            for (const auto key : keys) {
                layer.push(key);
            }
            qd::insert_descending<T, typename TestType::B>(layer, e);
            REQUIRE(std::vector<T>(layer.data(), layer.data() + layer.size()) == expected);
        }
    }
}

TEST_CASE("sort_unstable_small matches std::sort up to 32 keys", "[detail]") {
    SplitMix rng;
    for (std::size_t len = 0; len <= 32; ++len) {
        for (int pattern = 0; pattern < 6; ++pattern) {
            for (int round = 0; round < 200; ++round) {
                std::vector<std::int64_t> v(len);
                for (std::size_t i = 0; i < len; ++i) {
                    switch (pattern) {
                    case 0:
                        v[i] = mixed_key<std::int64_t>(rng);
                        break;
                    case 1:
                        v[i] = static_cast<std::int64_t>(rng.next() % 3);
                        break;
                    case 2:
                        v[i] = static_cast<std::int64_t>(i);
                        break;
                    case 3:
                        v[i] = -static_cast<std::int64_t>(i);
                        break;
                    case 4:
                        v[i] = -static_cast<std::int64_t>(i / 2);
                        break;
                    default:
                        v[i] = static_cast<std::int64_t>(i) - (i == len / 2 ? 100 : 0);
                        break;
                    }
                }
                INFO("len " << len << " pattern " << pattern);
                for (const bool descending : {false, true}) {
                    auto actual = v;
                    auto expected = v;
                    if (descending) {
                        qd::sort_unstable_small(actual.data(), len, std::greater<>{});
                        std::sort(expected.begin(), expected.end(), std::greater<>{});
                    } else {
                        qd::sort_unstable_small(actual.data(), len, std::less<>{});
                        std::sort(expected.begin(), expected.end());
                    }
                    REQUIRE(actual == expected);
                }
            }
        }
    }
}

TEMPLATE_TEST_CASE("sort_terminal_descending matches std::sort up to 16 keys", "[detail]",
                   std::int32_t, std::uint32_t, std::int64_t, std::uint64_t) {
    SplitMix rng;
    for (std::size_t len = 0; len <= 16; ++len) {
        for (int round = 0; round < 500; ++round) {
            // Slots past `len` must keep their contents.
            std::vector<TestType> layer(17, TestType{7});
            for (std::size_t i = 0; i < len; ++i) {
                layer[i] = round % 2 == 0 ? mixed_key<TestType>(rng)
                                          : static_cast<TestType>(rng.next() % 4);
            }
            auto expected = layer;
            std::sort(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(len),
                      std::greater<>{});
            INFO("len " << len << " round " << round);
            qd::sort_terminal_descending(layer.data(), len);
            REQUIRE(layer == expected);
        }
    }
}
