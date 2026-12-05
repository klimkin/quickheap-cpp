#include "key_value.hpp"

#include <cstdlib>
#include <iostream>
#include <new>
#include <vector>

namespace {
int allocations_before_failure = -1;

bool take_allocation() {
    if (allocations_before_failure == 0) return false;
    if (allocations_before_failure > 0) --allocations_before_failure;
    return true;
}
}

// Layer vectors grow through `realloc`; the outer layer table grows through `operator new`.
// Both draw from one budget, so a failure can land on either.
extern "C" void* __libc_realloc(void* storage, std::size_t count) noexcept;

extern "C" void* realloc(void* storage, std::size_t count) noexcept {
    return take_allocation() ? __libc_realloc(storage, count) : nullptr;
}

void* operator new(std::size_t count) {
    if (!take_allocation()) throw std::bad_alloc();
    if (auto* storage = std::malloc(count == 0 ? 1 : count)) return storage;
    throw std::bad_alloc();
}

void operator delete(void* storage) noexcept { std::free(storage); }
void operator delete(void* storage, std::size_t) noexcept { std::free(storage); }

// Pushes fresh rows under an allocation budget until one push throws; returns false if
// none does.
template <typename T>
bool push_until_failure(quickheap::KvSimdQuickHeap<T>& heap, int budget, T& next_key) {
    for (int attempt = 0; attempt < 1024; ++attempt) {
        allocations_before_failure = budget;
        try {
            heap.push(next_key, static_cast<T>(next_key * 10));
        } catch (const std::bad_alloc&) {
            allocations_before_failure = -1;
            return true;
        }
        allocations_before_failure = -1;
        ++next_key;
    }
    return false;
}

template <typename T> bool retries_preserve_rows() {
    quickheap::KvSimdQuickHeap<T> heap;
    T next_key = 5;
    if (!push_until_failure(heap, 1, next_key) || !push_until_failure(heap, 0, next_key)) {
        return false;
    }
    heap.push(next_key, static_cast<T>(next_key * 10));
    for (T key = 5; key <= next_key; ++key) {
        if (heap.pop() != std::pair<T, T>{key, static_cast<T>(key * 10)}) {
            return false;
        }
    }
    return !heap.try_pop();
}

// Fails the first pop's partition under each small budget, then drains the heap: every row
// must come back once, in key order, with its value. Returns false if no pop threw.
template <typename T> bool pop_retries_preserve_rows() {
    constexpr int rows = 1000;
    bool any_thrown = false;
    for (int budget = 0; budget < 6; ++budget) {
        quickheap::KvSimdQuickHeap<T> heap;
        for (int i = 0; i < rows; ++i) {
            heap.push(static_cast<T>(i * 7919 % rows), static_cast<T>(i));
        }
        std::vector<bool> seen(rows, false);
        int popped = 0;
        T previous{};
        allocations_before_failure = budget;
        try {
            const auto row = heap.pop();
            seen[static_cast<int>(row.second)] = true;
            previous = row.first;
            ++popped;
        } catch (const std::bad_alloc&) {
            any_thrown = true;
        }
        allocations_before_failure = -1;
        while (auto row = heap.try_pop()) {
            const auto value = static_cast<int>(row->second);
            if (value < 0 || value >= rows || seen[value] || row->first < previous ||
                row->first != static_cast<T>(value * 7919 % rows)) {
                return false;
            }
            seen[value] = true;
            previous = row->first;
            ++popped;
        }
        if (popped != rows) {
            return false;
        }
    }
    return any_thrown;
}

int main() {
    if (!retries_preserve_rows<std::int32_t>() || !retries_preserve_rows<std::uint32_t>() ||
        !retries_preserve_rows<std::int64_t>() || !retries_preserve_rows<std::uint64_t>()) {
        std::cerr << "key-value allocation retry lost rows\n";
        return 1;
    }
    if (!pop_retries_preserve_rows<std::int32_t>() || !pop_retries_preserve_rows<std::uint32_t>() ||
        !pop_retries_preserve_rows<std::int64_t>() || !pop_retries_preserve_rows<std::uint64_t>()) {
        std::cerr << "key-value pop allocation retry lost rows\n";
        return 1;
    }
    std::cout << "key-value allocation retries preserve rows\n";
}
