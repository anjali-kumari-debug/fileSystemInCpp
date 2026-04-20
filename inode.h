#ifndef INODE_H
#define INODE_H

#include <stdint.h>
#include <stdbool.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>

#define MAX_BLOCKS_PER_INODE 1024
#define MAX_NAME_LENGTH 256
#define DEFAULT_PERMISSIONS 0755

typedef struct {
    int inode_number;
    bool is_directory;
    char name[MAX_NAME_LENGTH];
    int parent_inode;  // -1 if no parent (root)
    size_t size;  // File size in bytes
    time_t created_at;
    time_t modified_at;
    time_t accessed_at;
    mode_t permissions;
    int block_numbers[MAX_BLOCKS_PER_INODE];
    int block_count;  // Number of blocks used
    int link_count;
} Inode;

// Function prototypes
Inode* inode_create(int inode_number, bool is_directory, const char* name, int parent_inode);
void inode_destroy(Inode* inode);
bool inode_add_block(Inode* inode, int block_number);
bool inode_remove_block(Inode* inode, int block_number);
void inode_update_size(Inode* inode, size_t new_size);
void inode_update_modified_time(Inode* inode);
void inode_update_accessed_time(Inode* inode);
void inode_update_created_time(Inode* inode);

#endif // INODE_H
