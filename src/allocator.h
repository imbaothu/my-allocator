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
static constexpr size_t NUM_CLASSES   = 9;
static constexpr size_t SIZE_CLASSES[NUM_CLASSES] = {
    8, 16, 32, 64, 128, 256, 512, 1024, 2048
};
static constexpr size_t LARGE_THRESHOLD = 2048;
static constexpr size_t CHUNK_SIZE      = 65536; // 64 KB per slab

// ─── Public API ──────────────────────────────────────────────────────────────
void  allocator_init();   // call once before use to pre-warm slabs
void* my_malloc(size_t size);
void  my_free(void* ptr);
void* my_realloc(void* ptr, size_t size);

// ─── Internals (exposed for testing) ─────────────────────────────────────────
int    size_class_index(size_t size);   // -1 if large
Block* find_free_block(int cls);
Block* carve_from_slab(int cls);
void   return_to_bin(Block* block);
void*  large_alloc(size_t size);
void   large_free(Block* block);