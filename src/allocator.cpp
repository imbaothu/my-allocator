#include "allocator.h"
#include <sys/mman.h>
#include <cstring>
#include <cassert>

// ─── Per-class free lists ─────────────────────────────────────────────────────
// free_lists[i] = head of the free list for SIZE_CLASSES[i]
static Block* free_lists[NUM_CLASSES] = {};

// ─── Slab state (one active slab per class) ───────────────────────────────────
static char* slab_current[NUM_CLASSES] = {};
static char* slab_end[NUM_CLASSES]     = {};

// ─── Helpers ──────────────────────────────────────────────────────────────────

static void* raw_mmap(size_t size) {
    void* p = mmap(nullptr, size,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS,
                   -1, 0);
    return (p == MAP_FAILED) ? nullptr : p;
}

// Round size up to the next size class; return its index.
// Returns -1 if size > LARGE_THRESHOLD.
int size_class_index(size_t size) {
    for (int i = 0; i < (int)NUM_CLASSES; i++) {
        if (size <= SIZE_CLASSES[i]) return i;
    }
    return -1; // large
}

// ─── Init: pre-warm all slabs ─────────────────────────────────────────────────
// Call once before benchmarking to eliminate cold-start mmap spikes from p999.
void allocator_init() {
    for (int i = 0; i < (int)NUM_CLASSES; i++) {
        char* mem = (char*)raw_mmap(CHUNK_SIZE);
        if (!mem) continue;
        slab_current[i] = mem;
        slab_end[i]     = mem + CHUNK_SIZE;
    }
}

// ─── Small/medium allocation ──────────────────────────────────────────────────

// Pop a block from the free list for class `cls`.
Block* find_free_block(int cls) {
    Block* b = free_lists[cls];
    if (b) {
        free_lists[cls] = b->next;
        b->next = nullptr;
        b->free = false;
    }
    return b;
}

// Carve one block out of the current slab for class `cls`.
// If the slab is exhausted, allocate a new one.
Block* carve_from_slab(int cls) {
    size_t payload  = SIZE_CLASSES[cls];
    size_t needed   = sizeof(Block) + payload;

    // Need a new slab?
    if (slab_current[cls] == nullptr ||
        slab_current[cls] + needed > slab_end[cls]) {

        size_t slab_size = CHUNK_SIZE;
        // Make sure at least one block fits
        if (slab_size < needed) slab_size = needed;

        char* mem = (char*)raw_mmap(slab_size);
        if (!mem) return nullptr;

        slab_current[cls] = mem;
        slab_end[cls]     = mem + slab_size;
    }

    Block* b = (Block*)slab_current[cls];
    slab_current[cls] += needed;

    b->size = payload;
    b->free = false;
    b->next = nullptr;
    return b;
}

// Push a block back onto the free list for its class.
void return_to_bin(Block* block) {
    int cls = size_class_index(block->size);
    assert(cls >= 0); // should never be called for large blocks

    block->free = true;
    block->next = free_lists[cls];
    free_lists[cls] = block;
}

// ─── Large allocation (> LARGE_THRESHOLD) ────────────────────────────────────
// Each large alloc gets its own mmap region; header sits at the front.

void* large_alloc(size_t size) {
    size_t total = sizeof(Block) + size;
    Block* b = (Block*)raw_mmap(total);
    if (!b) return nullptr;

    b->size = size;
    b->free = false;
    b->next = nullptr;
    return (void*)(b + 1);
}

void large_free(Block* block) {
    size_t total = sizeof(Block) + block->size;
    munmap(block, total);
}

// ─── Public API ───────────────────────────────────────────────────────────────

void* my_malloc(size_t size) {
    if (size == 0) return nullptr;

    int cls = size_class_index(size);

    if (cls < 0) {
        // Large allocation
        return large_alloc(size);
    }

    // Try free list first (O(1))
    Block* b = find_free_block(cls);
    if (b) return (void*)(b + 1);

    // Carve from slab
    b = carve_from_slab(cls);
    if (!b) return nullptr;

    return (void*)(b + 1);
}

void my_free(void* ptr) {
    if (!ptr) return;

    Block* b = (Block*)ptr - 1;

    if (b->size > LARGE_THRESHOLD) {
        large_free(b);
        return;
    }

    return_to_bin(b);
}

void* my_realloc(void* ptr, size_t new_size) {
    if (!ptr)     return my_malloc(new_size);
    if (!new_size) { my_free(ptr); return nullptr; }

    Block* b = (Block*)ptr - 1;

    // Already fits in same size class — no-op
    if (new_size <= b->size) return ptr;

    void* new_ptr = my_malloc(new_size);
    if (!new_ptr) return nullptr;

    memcpy(new_ptr, ptr, b->size);
    my_free(ptr);
    return new_ptr;
}