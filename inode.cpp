#include "inode.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdio.h>

Inode* inode_create(int inode_number, bool is_directory, const char* name, int parent_inode) {
    Inode* inode = (Inode*)malloc(sizeof(Inode));
    if (!inode) {
        return NULL;
    }

    memset(inode, 0, sizeof(Inode));
    inode->inode_number = inode_number;
    inode->is_directory = is_directory;
    inode->parent_inode = parent_inode;
    inode->size = 0;
    inode->block_count = 0;
    inode->link_count = 1;
    inode->permissions = DEFAULT_PERMISSIONS;

    if (name) {
        strncpy(inode->name, name, MAX_NAME_LENGTH - 1);
        inode->name[MAX_NAME_LENGTH - 1] = '\0';
    }

    time_t now = time(NULL);
    inode->created_at = now;
    inode->modified_at = now;
    inode->accessed_at = now;

    return inode;
}

void inode_destroy(Inode* inode) {
    if (inode) {
        free(inode);
    }
}

bool inode_add_block(Inode* inode, int block_number) {
    if (!inode || inode->block_count >= MAX_BLOCKS_PER_INODE) {
        return false;
    }

    // Check if block already exists
    for (int i = 0; i < inode->block_count; i++) {
        if (inode->block_numbers[i] == block_number) {
            return false;
        }
    }

    inode->block_numbers[inode->block_count++] = block_number;
    inode_update_modified_time(inode);
    return true;
}

bool inode_remove_block(Inode* inode, int block_number) {
    if (!inode) {
        return false;
    }

    for (int i = 0; i < inode->block_count; i++) {
        if (inode->block_numbers[i] == block_number) {
            // Shift remaining blocks
            for (int j = i; j < inode->block_count - 1; j++) {
                inode->block_numbers[j] = inode->block_numbers[j + 1];
            }
            inode->block_count--;
            inode_update_modified_time(inode);
            return true;
        }
    }

    return false;
}

void inode_update_size(Inode* inode, size_t new_size) {
    if (inode) {
        inode->size = new_size;
        inode_update_modified_time(inode);
    }
}

void inode_update_modified_time(Inode* inode) {
    if (inode) {
        inode->modified_at = time(NULL);
    }
}

void inode_update_accessed_time(Inode* inode) {
    if (inode) {
        inode->accessed_at = time(NULL);
    }
}

void inode_update_created_time(Inode* inode) {
    if (inode) {
        inode->created_at = time(NULL);
    }
}
