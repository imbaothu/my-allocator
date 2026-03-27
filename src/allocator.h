#pragma once
#include <cstddef>
#include <cstdint>

// ─── Block header ────────────────────────────────────────────────────────────
struct Block {
    size_t size;   // usable payload size (not including header)
    bool   free;
    Block* next;
};

// ─── Size classes ────────────────────────────────────────────────────────────
// Bins: 8, 16, 32, 64, 128, 256, 512, 1024, 2048  → index 0-8
// Anything larger goes to a dedicated mmap (large alloc)
static constexpr size_t NUM_CLASSES     = 9;
static constexpr size_t SIZE_CLASSES[NUM_CLASSES] = {
    8, 16, 32, 64, 128, 256, 512, 1024, 2048
};
static constexpr size_t LARGE_THRESHOLD = 2048;
static constexpr size_t CHUNK_SIZE      = 65536; // 64 KB per slab

// ─── Thread-local cache ───────────────────────────────────────────────────────
// Each thread owns:
//   - a free list per size class       (hot path, no lock)
//   - a slab per size class            (refill path, no lock)
//
// The global mutex is only acquired when a thread needs a brand-new mmap,
// which happens O(1) times per slab lifetime (~64KB / block_size allocations).
struct ThreadCache {
    // free list
    Block* lists[NUM_CLASSES]  = {};
    int    counts[NUM_CLASSES] = {};

    // per-thread slab (bump pointer, no mutex needed)
    char*  slab_current[NUM_CLASSES] = {};
    char*  slab_end[NUM_CLASSES]     = {};
};

// ─── Public API ──────────────────────────────────────────────────────────────
void  allocator_init();
void* my_malloc(size_t size);
void  my_free(void* ptr);
void* my_realloc(void* ptr, size_t size);

// ─── Internals ───────────────────────────────────────────────────────────────
int    size_class_index(size_t size);
Block* carve_from_thread_slab(int cls);  // thread-owned slab, no mutex
void*  large_alloc(size_t size);
void   large_free(Block* block);