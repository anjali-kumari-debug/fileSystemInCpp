#ifndef FILESYSTEM_H
#define FILESYSTEM_H

#include "inode.h"
#include "block.h"
#include <stdbool.h>
#include <stddef.h>

#define MAX_INODES 10000
#define DEFAULT_TOTAL_BLOCKS 1024
#define DEFAULT_BLOCK_SIZE 4096
#define MAX_HISTORY_SIZE 100
#define MAX_PATH_LENGTH 4096

typedef struct {
    int total_blocks;
    size_t block_size;
    int next_inode_number;
    int current_directory;

    Inode* inodes[MAX_INODES];
    int inode_count;

    Block** blocks;
    int* free_blocks;
    int free_block_count;

    char storage_path[MAX_PATH_LENGTH];

    // History for versioning
    void** history;
    int history_count;
    int max_history_size;
} FileSystem;

// Function prototypes
FileSystem* filesystem_create(int total_blocks, size_t block_size, const char* storage_path);
void filesystem_destroy(FileSystem* fs);

// File operations
bool filesystem_create_file(FileSystem* fs, const char* path);
bool filesystem_delete_file(FileSystem* fs, const char* path);
bool filesystem_write_file(FileSystem* fs, const char* path, const uint8_t* data, size_t data_size);
uint8_t* filesystem_read_file(FileSystem* fs, const char* path, size_t* data_size);

// Directory operations
bool filesystem_create_directory(FileSystem* fs, const char* path);
bool filesystem_delete_directory(FileSystem* fs, const char* path, bool recursive);
bool filesystem_change_directory(FileSystem* fs, const char* path);
char* filesystem_get_current_path(FileSystem* fs);

// Listing
typedef struct {
    char name[MAX_NAME_LENGTH];
    bool is_directory;
} DirectoryEntry;

DirectoryEntry* filesystem_list_directory(FileSystem* fs, const char* path, int* count);

// Disk usage
typedef struct {
    int total_blocks;
    int used_blocks;
    int free_blocks;
    size_t total_size;
    size_t used_size;
    size_t free_size;
    int file_count;
    int directory_count;
    size_t total_file_size;
    size_t block_size;
    double usage_percent;
} DiskUsage;

DiskUsage filesystem_get_disk_usage(FileSystem* fs);

// Detailed disk usage structures
typedef struct {
    int block_number;
    size_t data_size;
    size_t block_size;
    double utilization;
} BlockDetail;

typedef struct {
    int inode;
    char name[MAX_NAME_LENGTH];
    char type[16];  // "DIR" or "FILE"
} ChildInfo;

typedef struct {
    int inode_number;
    char name[MAX_NAME_LENGTH];
    char type[16];  // "DIRECTORY" or "FILE"
    char path[MAX_PATH_LENGTH];
    int parent_inode;
    char parent_name[MAX_NAME_LENGTH];
    size_t size;
    int block_count;
    int block_numbers[MAX_BLOCKS_PER_INODE];
    BlockDetail* block_details;
    int block_detail_count;
    ChildInfo* children;
    int children_count;
    int link_count;
    time_t created_at;
    time_t modified_at;
    time_t accessed_at;
    char permissions[16];
} InodeDetail;

typedef struct {
    bool used;
    int inode_number;
    char inode_name[MAX_NAME_LENGTH];
} BlockAllocationInfo;

typedef struct DirectoryTreeNode {
    int inode;
    char name[MAX_NAME_LENGTH];
    char type[16];
    size_t size;
    int* blocks;
    int block_count;
    struct DirectoryTreeNode** children;
    int children_count;
} DirectoryTreeNode;

typedef struct {
    int inode;
    char name[MAX_NAME_LENGTH];
    size_t file_size;
    int blocks_allocated;
    size_t space_allocated;
    double utilization_percent;
    size_t wasted_space;
} BlockUtilization;

typedef struct {
    DiskUsage summary;
    InodeDetail* inodes;
    int inode_count;
    BlockAllocationInfo* block_allocation_map;
    DirectoryTreeNode* directory_tree;
    BlockUtilization* block_utilization;
    int block_utilization_count;
    int* free_blocks_list;
    int free_blocks_count;
    int* used_blocks_list;
    int used_blocks_count;
} DetailedDiskUsage;

DetailedDiskUsage* filesystem_get_detailed_disk_usage(FileSystem* fs);
void filesystem_free_detailed_disk_usage(DetailedDiskUsage* details);

// Persistence
bool filesystem_save_to_disk(FileSystem* fs);
bool filesystem_load_from_disk(FileSystem* fs);

// History
void filesystem_save_state_to_history(FileSystem* fs, const char* operation, const char* details);
bool filesystem_restore_from_history(FileSystem* fs, int index);
int filesystem_get_history_count(FileSystem* fs);

// Internal helpers
Inode* filesystem_get_inode_by_path(FileSystem* fs, const char* path);
char* filesystem_get_path_by_inode(FileSystem* fs, Inode* inode);
int filesystem_allocate_block(FileSystem* fs);
void filesystem_free_block(FileSystem* fs, int block_number);
Inode* filesystem_create_inode(FileSystem* fs, bool is_directory, const char* name, int parent_inode);

#endif // FILESYSTEM_H
