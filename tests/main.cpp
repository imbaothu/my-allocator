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

// ─── Test 5: Multithreaded contention ────────────────────────────────────────
#include <thread>
#include <atomic>

void thread_worker_my(int ops, std::atomic<long>& total_ns) {
    std::vector<long> samples(ops);
    for (int i = 0; i < ops; i++) {
        auto t0 = clk::now();
        void* p = my_malloc(32);
        samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
        my_free(p);
    }
    long sum = 0;
    for (auto x : samples) sum += x;
    total_ns.fetch_add(sum);
}

void thread_worker_std(int ops, std::atomic<long>& total_ns) {
    std::vector<long> samples(ops);
    for (int i = 0; i < ops; i++) {
        auto t0 = clk::now();
        void* p = malloc(32);
        samples[i] = std::chrono::duration_cast<ns>(clk::now() - t0).count();
        free(p);
    }
    long sum = 0;
    for (auto x : samples) sum += x;
    total_ns.fetch_add(sum);
}

void benchmark_multithreaded(int num_threads) {
    const int OPS_PER_THREAD = 50000;
    int total_ops = num_threads * OPS_PER_THREAD;
    std::cout << "=== [Multithreaded: " << num_threads << " threads x "
              << OPS_PER_THREAD << " ops, size=32] ===\n";

    // my_malloc
    std::atomic<long> my_total_ns{0};
    {
        std::vector<std::thread> threads;
        auto wall0 = clk::now();
        for (int i = 0; i < num_threads; i++)
            threads.emplace_back(thread_worker_my, OPS_PER_THREAD, std::ref(my_total_ns));
        for (auto& t : threads) t.join();
        auto wall_us = std::chrono::duration_cast<std::chrono::microseconds>(clk::now() - wall0).count();
        long avg_ns = my_total_ns.load() / total_ops;
        std::cout << "  my_malloc  avg/op: " << avg_ns << " ns  wall: " << wall_us << " us\n";
    }

    // glibc malloc
    std::atomic<long> std_total_ns{0};
    {
        std::vector<std::thread> threads;
        auto wall0 = clk::now();
        for (int i = 0; i < num_threads; i++)
            threads.emplace_back(thread_worker_std, OPS_PER_THREAD, std::ref(std_total_ns));
        for (auto& t : threads) t.join();
        auto wall_us = std::chrono::duration_cast<std::chrono::microseconds>(clk::now() - wall0).count();
        long avg_ns = std_total_ns.load() / total_ops;
        std::cout << "  glibc      avg/op: " << avg_ns << " ns  wall: " << wall_us << " us\n";
    }
    std::cout << "\n";
}

int main() {
    allocator_init();
    benchmark_reuse();
    benchmark_bulk();
    benchmark_mixed_sizes();
    benchmark_large();
    benchmark_multithreaded(2);
    benchmark_multithreaded(4);
    benchmark_multithreaded(8);
    return 0;
}