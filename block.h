#ifndef BLOCK_H
#define BLOCK_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int block_number;
    size_t block_size;
    uint8_t* data;
    bool used;
    int inode_number;  // -1 if not allocated
} Block;

// Function prototypes
Block* block_create(int block_number, size_t block_size);
void block_destroy(Block* block);
size_t block_write_data(Block* block, const uint8_t* data, size_t data_size, size_t offset);
size_t block_read_data(Block* block, uint8_t* buffer, size_t buffer_size, size_t offset);
void block_clear(Block* block);

#endif // BLOCK_H
