#include "allocator.h"
#include <sys/mman.h>
#include <cstring>
#include <cassert>
#include <mutex>

// ─── Global mutex — only for mmap calls ──────────────────────────────────────
// Acquired at most once per 64KB slab per thread per size class.
// Everything else is thread-local and lock-free.
static std::mutex mmap_mutex;

// ─── Thread-local cache (one per thread) ─────────────────────────────────────
static thread_local ThreadCache tlc;

// ─── Helpers ─────────────────────────────────────────────────────────────────

static void* raw_mmap(size_t size) {
    // mmap itself is thread-safe at the OS level, but we serialize to avoid
    // thundering-herd on startup. Could be lock-free with atomic CAS later.
    std::lock_guard<std::mutex> lock(mmap_mutex);
    void* p = mmap(nullptr, size,
                   PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS,
                   -1, 0);
    return (p == MAP_FAILED) ? nullptr : p;
}

int size_class_index(size_t size) {
    for (int i = 0; i < (int)NUM_CLASSES; i++) {
        if (size <= SIZE_CLASSES[i]) return i;
    }
    return -1;
}

// ─── Per-thread slab (no mutex on bump pointer) ───────────────────────────────
// Each thread bumps its own slab_current[cls] independently.
// Only raw_mmap() acquires the global lock — once per slab lifetime.

Block* carve_from_thread_slab(int cls) {
    size_t payload = SIZE_CLASSES[cls];
    size_t needed  = sizeof(Block) + payload;

    // Need a new slab? One mmap per 64KB / needed bytes allocations.
    if (tlc.slab_current[cls] == nullptr ||
        tlc.slab_current[cls] + needed > tlc.slab_end[cls]) {

        size_t slab_size = CHUNK_SIZE < needed ? needed : CHUNK_SIZE;
        char* mem = (char*)raw_mmap(slab_size);
        if (!mem) return nullptr;

        tlc.slab_current[cls] = mem;
        tlc.slab_end[cls]     = mem + slab_size;
    }

    // Bump — no lock needed, this memory belongs to this thread
    Block* b = (Block*)tlc.slab_current[cls];
    tlc.slab_current[cls] += needed;

    b->size = payload;
    b->free = false;
    b->next = nullptr;
    return b;
}

// ─── Large allocation ─────────────────────────────────────────────────────────

void* large_alloc(size_t size) {
    size_t total = sizeof(Block) + size;
    // raw_mmap acquires mmap_mutex internally
    Block* b = (Block*)raw_mmap(total);
    if (!b) return nullptr;

    b->size = size;
    b->free = false;
    b->next = nullptr;
    return (void*)(b + 1);
}

void large_free(Block* block) {
    munmap(block, sizeof(Block) + block->size);
}

// ─── Init — pre-warm one slab per class on the calling thread ─────────────────
void allocator_init() {
    for (int i = 0; i < (int)NUM_CLASSES; i++) {
        char* mem = (char*)raw_mmap(CHUNK_SIZE);
        if (!mem) continue;
        tlc.slab_current[i] = mem;
        tlc.slab_end[i]     = mem + CHUNK_SIZE;
    }
}

// ─── Public API ───────────────────────────────────────────────────────────────

void* my_malloc(size_t size) {
    if (size == 0) return nullptr;

    int cls = size_class_index(size);
    if (cls < 0) return large_alloc(size);

    // Fast path 1: thread-local free list (no lock, O(1))
    if (tlc.lists[cls] != nullptr) {
        Block* b = tlc.lists[cls];
        tlc.lists[cls] = b->next;
        tlc.counts[cls]--;
        b->free = false;
        b->next = nullptr;
        return (void*)(b + 1);
    }

    // Fast path 2: thread-local slab bump (no lock, O(1))
    Block* b = carve_from_thread_slab(cls);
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

    int cls = size_class_index(b->size);
    assert(cls >= 0);

    // Return to thread-local free list (no lock, O(1))
    b->free = true;
    b->next = tlc.lists[cls];
    tlc.lists[cls] = b;
    tlc.counts[cls]++;
}

void* my_realloc(void* ptr, size_t new_size) {
    if (!ptr)      return my_malloc(new_size);
    if (!new_size) { my_free(ptr); return nullptr; }

    Block* b = (Block*)ptr - 1;
    if (new_size <= b->size) return ptr;

    void* new_ptr = my_malloc(new_size);
    if (!new_ptr) return nullptr;

    memcpy(new_ptr, ptr, b->size);
    my_free(ptr);
    return new_ptr;
}