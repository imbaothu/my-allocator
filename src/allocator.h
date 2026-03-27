#pragma once
#include <cstddef>

struct Block {
    size_t size;
    bool free;
    Block* next;
};

void* request_memory(size_t size);
Block* request_block(size_t size);
Block* find_free_block(size_t size);
void* my_malloc(size_t size);
void my_free(void* ptr);
void coalesce_free_blocks();
void split_block(Block* block, size_t size);
void* request_from_chunk(size_t size);