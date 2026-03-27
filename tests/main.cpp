#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cstring>
#include "../src/allocator.h"

using ns = std::chrono::nanoseconds;
using clk = std::chrono::high_resolution_clock;

// ─── Percentile helper ────────────────────────────────────────────────────────
struct Stats {
    long p50, p99, p999, total_us;
};

Stats compute_stats(std::vector<long>& samples) {
    std::sort(samples.begin(), samples.end());
    size_t n = samples.size();
    Stats s;
    s.p50     = samples[n * 50 / 100];
    s.p99     = samples[n * 99 / 100];
    s.p999    = samples[n * 999 / 1000 < n ? n * 999 / 1000 : n - 1];
    s.total_us = 0;
    for (auto x : samples) s.total_us += x;
    s.total_us /= 1000; // ns → us
    return s;
}

void print_stats(const char* label, Stats& s, int N) {
    std::cout << "  " << label << "\n"
              << "    total:  " << s.total_us << " us  (" << N << " ops)\n"
              << "    p50:    " << s.p50  << " ns\n"
              << "    p99:    " << s.p99  << " ns\n"
              << "    p999:   " << s.p999 << " ns\n\n";
}

// ─── Test 1: Reuse-heavy (malloc + free in tight loop) ────────────────────────
void benchmark_reuse() {
    const int N = 100000;
    std::cout << "=== [Reuse-heavy: " << N << " ops, size=32] ===\n";

    std::vector<long> my_samples(N), std_samples(N);

    for (int i = 0; i < N; i++) {
        auto t0 = clk::now();
        void* p = my_malloc(32);
        auto t1 = clk::now();
        my_free(p);
        my_samples[i] = std::chrono::duration_cast<ns>(t1 - t0).count();
    }

    for (int i = 0; i < N; i++) {
        auto t0 = clk::now();
        void* p = malloc(32);
        auto t1 = clk::now();
        free(p);
        std_samples[i] = std::chrono::duration_cast<ns>(t1 - t0).count();
    }

    auto ms = compute_stats(my_samples);
    auto ss = compute_stats(std_samples);
    print_stats("my_malloc", ms, N);
    print_stats("glibc malloc", ss, N);
}

// ─── Test 2: Bulk allocate then bulk free ─────────────────────────────────────
void benchmark_bulk() {
    const int N = 10000;
    std::cout << "=== [Bulk alloc then bulk free: " << N << " ops, size=32] ===\n";

    std::vector<void*> ptrs(N);
    std::vector<long> my_samples(N), std_samples(N);

    for (int i = 0; i < N; i++) {
        auto t0 = clk::now();
        ptrs[i] = my_malloc(32);
        my_samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
    }
    for (int i = 0; i < N; i++) my_free(ptrs[i]);

    for (int i = 0; i < N; i++) {
        auto t0 = clk::now();
        ptrs[i] = malloc(32);
        std_samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
    }
    for (int i = 0; i < N; i++) free(ptrs[i]);

    auto ms = compute_stats(my_samples);
    auto ss = compute_stats(std_samples);
    print_stats("my_malloc", ms, N);
    print_stats("glibc malloc", ss, N);
}

// ─── Test 3: Mixed sizes ──────────────────────────────────────────────────────
void benchmark_mixed_sizes() {
    const int N = 10000;
    const size_t sizes[5] = {8, 16, 32, 64, 128};
    std::cout << "=== [Mixed sizes: " << N << " ops, sizes={8,16,32,64,128}] ===\n";

    std::vector<void*> ptrs(N);
    std::vector<long> my_samples(N), std_samples(N);

    for (int i = 0; i < N; i++) {
        size_t sz = sizes[i % 5];
        auto t0 = clk::now();
        ptrs[i] = my_malloc(sz);
        my_samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
    }
    for (int i = 0; i < N; i++) my_free(ptrs[i]);

    for (int i = 0; i < N; i++) {
        size_t sz = sizes[i % 5];
        auto t0 = clk::now();
        ptrs[i] = malloc(sz);
        std_samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
    }
    for (int i = 0; i < N; i++) free(ptrs[i]);

    auto ms = compute_stats(my_samples);
    auto ss = compute_stats(std_samples);
    print_stats("my_malloc", ms, N);
    print_stats("glibc malloc", ss, N);
}

// ─── Test 4: Large allocation ────────────────────────────────────────────────
void benchmark_large() {
    const int N = 1000;
    std::cout << "=== [Large alloc: " << N << " ops, size=8192] ===\n";

    std::vector<long> my_samples(N), std_samples(N);

    for (int i = 0; i < N; i++) {
        auto t0 = clk::now();
        void* p = my_malloc(8192);
        my_samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
        my_free(p);
    }

    for (int i = 0; i < N; i++) {
        auto t0 = clk::now();
        void* p = malloc(8192);
        std_samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
        free(p);
    }

    auto ms = compute_stats(my_samples);
    auto ss = compute_stats(std_samples);
    print_stats("my_malloc", ms, N);
    print_stats("glibc malloc", ss, N);
}

int main() {
    allocator_init(); // pre-warm slabs before any benchmark
    benchmark_reuse();
    benchmark_bulk();
    benchmark_mixed_sizes();
    benchmark_large();
    return 0;
}