#include "allocator.h"
#include <sys/mman.h>

Block* global_base = nullptr;
static char* heap_start = nullptr;
static char* heap_end = nullptr;
static char* heap_current = nullptr;

const size_t CHUNK_SIZE = 4096;

void* request_memory(size_t size) {
    void* ptr = mmap(
        nullptr,
        size,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );

    if (ptr == MAP_FAILED) {
        return nullptr;
    }

    return ptr;
}

Block* find_free_block(size_t size) {
    Block* current = global_base;

    while (current != nullptr) {
        if (current->free && current->size >= size) {
            return current;
        }
        current = current->next;
    }

    return nullptr;
}

Block* request_block(size_t size) {
    size_t total_size = sizeof(Block) + size;

    void* mem = request_memory(total_size);
    if (!mem) return nullptr;

    Block* block = (Block*)mem;
    block->size = size;
    block->free = false;
    block->next = nullptr;

    return block;
}

void* my_malloc(size_t size) {
    if (size == 0) return nullptr;

    Block* block = find_free_block(size);

    if (block != nullptr) {
        split_block(block, size);
        block->free = false;
        return (void*)(block + 1);
    }

    block = (Block*) request_from_chunk(size);
    if (!block) return nullptr;

    if (global_base == nullptr) {
        global_base = block;
    } else {
        Block* current = global_base;
        while (current->next != nullptr) {
            current = current->next;
        }
        current->next = block;
    }

    return (void*)(block + 1);
}
void my_free(void* ptr) {
    if (!ptr) return;

    Block* block = (Block*)ptr - 1;
    block->free = true;
    coalesce_free_blocks();
}
void coalesce_free_blocks() {
    Block* current = global_base;

    while (current != nullptr && current->next != nullptr) {
        char* current_end = (char*)(current + 1) + current->size;
        Block* next_block = current->next;

        if (current->free && next_block->free &&
            current_end == (char*)next_block) {
            
            current->size += sizeof(Block) + next_block->size;
            current->next = next_block->next;
        } else {
            current = current->next;
        }
    }
}
void split_block(Block* block, size_t size) {
    if (block->size < size + sizeof(Block) + 1) {
        return;
    }

    char* block_start = (char*)(block + 1);
    Block* new_block = (Block*)(block_start + size);

    new_block->size = block->size - size - sizeof(Block);
    new_block->free = true;
    new_block->next = block->next;

    block->size = size;
    block->next = new_block;
}

void* request_from_chunk(size_t size) {
    size_t total_size = sizeof(Block) + size;

    // If no chunk yet OR not enough space → get new chunk
    if (heap_current == nullptr || heap_current + total_size > heap_end) {
        void* mem = request_memory(CHUNK_SIZE);
        if (!mem) return nullptr;

        heap_start = (char*)mem;
        heap_current = heap_start;
        heap_end = heap_start + CHUNK_SIZE;
    }

    // allocate from chunk
    Block* block = (Block*)heap_current;
    heap_current += total_size;

    block->size = size;
    block->free = false;
    block->next = nullptr;

    return block;
}