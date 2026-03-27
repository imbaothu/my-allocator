#include <chrono>
#include <cstdlib>
#include <iostream>
#include "../src/allocator.h"

void benchmark_reuse() {
    const int N = 100000;

    auto start1 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        void* p = my_malloc(32);
        my_free(p);
    }
    auto end1 = std::chrono::high_resolution_clock::now();

    auto my_time = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();

    auto start2 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        void* p = malloc(32);
        free(p);
    }
    auto end2 = std::chrono::high_resolution_clock::now();

    auto std_time = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    std::cout << "[Reuse test]\n";
    std::cout << "my_malloc: " << my_time << " us\n";
    std::cout << "malloc:    " << std_time << " us\n\n";
}

void benchmark_bulk() {
    const int N = 10000;
    void* ptrs[N];

    auto start1 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        ptrs[i] = my_malloc(32);
    }
    for (int i = 0; i < N; i++) {
        my_free(ptrs[i]);
    }
    auto end1 = std::chrono::high_resolution_clock::now();

    auto my_time = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();

    auto start2 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        ptrs[i] = malloc(32);
    }
    for (int i = 0; i < N; i++) {
        free(ptrs[i]);
    }
    auto end2 = std::chrono::high_resolution_clock::now();

    auto std_time = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    std::cout << "[Bulk allocation test]\n";
    std::cout << "my_malloc: " << my_time << " us\n";
    std::cout << "malloc:    " << std_time << " us\n\n";
}

void benchmark_mixed_sizes() {
    const int N = 10000;
    void* ptrs[N];
    const size_t sizes[5] = {8, 16, 32, 64, 128};

    auto start1 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        ptrs[i] = my_malloc(sizes[i % 5]);
    }
    for (int i = 0; i < N; i++) {
        my_free(ptrs[i]);
    }
    auto end1 = std::chrono::high_resolution_clock::now();

    auto my_time = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();

    auto start2 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < N; i++) {
        ptrs[i] = malloc(sizes[i % 5]);
    }
    for (int i = 0; i < N; i++) {
        free(ptrs[i]);
    }
    auto end2 = std::chrono::high_resolution_clock::now();

    auto std_time = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    std::cout << "[Mixed-size allocation test]\n";
    std::cout << "my_malloc: " << my_time << " us\n";
    std::cout << "malloc:    " << std_time << " us\n\n";
}

int main() {
    benchmark_reuse();
    benchmark_bulk();
    benchmark_mixed_sizes();
    return 0;
}