#include "block.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

Block* block_create(int block_number, size_t block_size) {
    Block* block = (Block*)malloc(sizeof(Block));
    if (!block) {
        return NULL;
    }

    block->block_number = block_number;
    block->block_size = block_size;
    block->data = (uint8_t*)calloc(block_size, sizeof(uint8_t));
    if (!block->data) {
        free(block);
        return NULL;
    }

    block->used = false;
    block->inode_number = -1;

    return block;
}

void block_destroy(Block* block) {
    if (block) {
        if (block->data) {
            free(block->data);
        }
        free(block);
    }
}

size_t block_write_data(Block* block, const uint8_t* data, size_t data_size, size_t offset) {
    if (!block || !data || offset >= block->block_size) {
        return 0;
    }

    size_t bytes_to_write = data_size;
    if (offset + bytes_to_write > block->block_size) {
        bytes_to_write = block->block_size - offset;
    }

    memcpy(block->data + offset, data, bytes_to_write);
    block->used = true;

    return bytes_to_write;
}

size_t block_read_data(Block* block, uint8_t* buffer, size_t buffer_size, size_t offset) {
    if (!block || !buffer || offset >= block->block_size) {
        return 0;
    }

    size_t bytes_to_read = buffer_size;
    if (offset + bytes_to_read > block->block_size) {
        bytes_to_read = block->block_size - offset;
    }

    memcpy(buffer, block->data + offset, bytes_to_read);

    return bytes_to_read;
}

void block_clear(Block* block) {
    if (block && block->data) {
        memset(block->data, 0, block->block_size);
        block->used = false;
        block->inode_number = -1;
    }
}
