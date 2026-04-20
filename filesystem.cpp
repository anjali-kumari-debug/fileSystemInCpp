#include "filesystem.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <time.h>

// Helper function to split path
static void split_path(const char* path, char** parts, int* part_count) {
    char* path_copy = strdup(path);
    char* token = strtok(path_copy, "/");
    *part_count = 0;

    while (token != NULL && *part_count < 100) {
        parts[*part_count] = strdup(token);
        (*part_count)++;
        token = strtok(NULL, "/");
    }

    free(path_copy);
}

// Helper function to free path parts
static void free_path_parts(char** parts, int part_count) {
    for (int i = 0; i < part_count; i++) {
        free(parts[i]);
    }
}

FileSystem* filesystem_create(int total_blocks, size_t block_size, const char* storage_path) {
    FileSystem* fs = (FileSystem*)calloc(1, sizeof(FileSystem));
    if (!fs) {
        return NULL;
    }

    fs->total_blocks = total_blocks;
    fs->block_size = block_size;
    fs->next_inode_number = 1;
    fs->current_directory = 0;
    fs->inode_count = 0;
    fs->free_block_count = total_blocks;
    fs->max_history_size = MAX_HISTORY_SIZE;
    fs->history_count = 0;

    if (storage_path) {
        strncpy(fs->storage_path, storage_path, MAX_PATH_LENGTH - 1);
        fs->storage_path[MAX_PATH_LENGTH - 1] = '\0';
    } else {
        strcpy(fs->storage_path, "filesystem.dat");
    }

    // Allocate blocks array
    fs->blocks = (Block**)calloc(total_blocks, sizeof(Block*));
    if (!fs->blocks) {
        free(fs);
        return NULL;
    }

    // Initialize blocks
    for (int i = 0; i < total_blocks; i++) {
        fs->blocks[i] = block_create(i, block_size);
        if (!fs->blocks[i]) {
            // Cleanup on failure
            for (int j = 0; j < i; j++) {
                block_destroy(fs->blocks[j]);
            }
            free(fs->blocks);
            free(fs);
            return NULL;
        }
    }

    // Allocate free blocks list
    fs->free_blocks = (int*)malloc(total_blocks * sizeof(int));
    if (!fs->free_blocks) {
        for (int i = 0; i < total_blocks; i++) {
            block_destroy(fs->blocks[i]);
        }
        free(fs->blocks);
        free(fs);
        return NULL;
    }

    // Initialize free blocks list
    for (int i = 0; i < total_blocks; i++) {
        fs->free_blocks[i] = i;
    }

    // Create root directory (inode 0)
    Inode* root = inode_create(0, true, "/", -1);
    if (!root) {
        for (int i = 0; i < total_blocks; i++) {
            block_destroy(fs->blocks[i]);
        }
        free(fs->blocks);
        free(fs->free_blocks);
        free(fs);
        return NULL;
    }

    fs->inodes[0] = root;
    fs->inode_count = 1;

    // Allocate history
    fs->history = (void**)calloc(MAX_HISTORY_SIZE, sizeof(void*));

    return fs;
}

void filesystem_destroy(FileSystem* fs) {
    if (!fs) {
        return;
    }

    // Destroy all inodes
    for (int i = 0; i < fs->inode_count; i++) {
        if (fs->inodes[i]) {
            inode_destroy(fs->inodes[i]);
        }
    }

    // Destroy all blocks
    if (fs->blocks) {
        for (int i = 0; i < fs->total_blocks; i++) {
            if (fs->blocks[i]) {
                block_destroy(fs->blocks[i]);
            }
        }
        free(fs->blocks);
    }

    if (fs->free_blocks) {
        free(fs->free_blocks);
    }

    // TODO: Free history entries

    if (fs->history) {
        free(fs->history);
    }

    free(fs);
}

Inode* filesystem_create_inode(FileSystem* fs, bool is_directory, const char* name, int parent_inode) {
    if (!fs || fs->inode_count >= MAX_INODES) {
        return NULL;
    }

    int inode_number = fs->next_inode_number++;
    Inode* inode = inode_create(inode_number, is_directory, name, parent_inode);
    if (!inode) {
        return NULL;
    }

    fs->inodes[fs->inode_count++] = inode;
    return inode;
}

int filesystem_allocate_block(FileSystem* fs) {
    if (!fs || fs->free_block_count == 0) {
        return -1;
    }

    int block_number = fs->free_blocks[--fs->free_block_count];
    return block_number;
}

void filesystem_free_block(FileSystem* fs, int block_number) {
    if (!fs || block_number < 0 || block_number >= fs->total_blocks) {
        return;
    }

    if (fs->blocks[block_number]) {
        block_clear(fs->blocks[block_number]);
    }

    // Add to free list if not already there
    for (int i = 0; i < fs->free_block_count; i++) {
        if (fs->free_blocks[i] == block_number) {
            return;  // Already in free list
        }
    }

    fs->free_blocks[fs->free_block_count++] = block_number;
}

Inode* filesystem_get_inode_by_path(FileSystem* fs, const char* path) {
    if (!fs || !path) {
        return NULL;
    }

    // Handle root
    if (strcmp(path, "/") == 0 || strlen(path) == 0) {
        return fs->inodes[0];
    }

    char* path_copy = strdup(path);
    char* parts[100];
    int part_count = 0;

    Inode* current = NULL;

    if (path[0] == '/') {
        // Absolute path
        current = fs->inodes[0];
        if (strlen(path) > 1) {
            split_path(path + 1, parts, &part_count);
        } else {
            part_count = 0;  // Just root "/"
        }
    } else {
        // Relative path
        current = fs->inodes[fs->current_directory];
        split_path(path, parts, &part_count);
    }

    // Traverse path
    for (int i = 0; i < part_count; i++) {
        if (!parts[i] || strlen(parts[i]) == 0) {
            continue;
        }

        bool found = false;
        for (int j = 0; j < fs->inode_count; j++) {
            Inode* inode = fs->inodes[j];
            if (inode && inode->parent_inode == current->inode_number &&
                strcmp(inode->name, parts[i]) == 0) {
                current = inode;
                found = true;
                break;
            }
        }

        if (!found) {
            free_path_parts(parts, part_count);
            free(path_copy);
            return NULL;
        }
    }

    free_path_parts(parts, part_count);
    free(path_copy);
    return current;
}

char* filesystem_get_path_by_inode(FileSystem* fs, Inode* inode) {
    if (!fs || !inode) {
        return NULL;
    }

    if (inode->inode_number == 0) {
        return strdup("/");
    }

    char path[MAX_PATH_LENGTH * 2] = {0};
    Inode* current = inode;
    char parts[100][MAX_NAME_LENGTH];
    int part_count = 0;

    while (current && current->inode_number != 0) {
        strncpy(parts[part_count++], current->name, MAX_NAME_LENGTH - 1);
        if (current->parent_inode >= 0 && current->parent_inode < fs->inode_count) {
            current = fs->inodes[current->parent_inode];
        } else {
            break;
        }
    }

    strcat(path, "/");
    for (int i = part_count - 1; i >= 0; i--) {
        strcat(path, parts[i]);
        if (i > 0) {
            strcat(path, "/");
        }
    }

    return strdup(path);
}

bool filesystem_create_file(FileSystem* fs, const char* path) {
    if (!fs || !path) {
        return false;
    }

    // Extract directory and filename
    char* path_copy = strdup(path);
    char* last_slash = strrchr(path_copy, '/');
    char* filename;
    char* dir_path;

    if (last_slash) {
        *last_slash = '\0';
        dir_path = path_copy;
        filename = last_slash + 1;
    } else {
        dir_path = NULL;
        filename = path_copy;
    }

    // Get parent directory
    Inode* parent = NULL;
    if (dir_path && strlen(dir_path) > 0) {
        parent = filesystem_get_inode_by_path(fs, dir_path);
    } else {
        parent = fs->inodes[fs->current_directory];
    }

    if (!parent || !parent->is_directory) {
        free(path_copy);
        return false;
    }

    // Check if file already exists
    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (inode && inode->parent_inode == parent->inode_number &&
            strcmp(inode->name, filename) == 0) {
            free(path_copy);
            return false;
        }
    }

    // Create new file inode
    Inode* file_inode = filesystem_create_inode(fs, false, filename, parent->inode_number);
    free(path_copy);

    if (file_inode) {
        filesystem_save_state_to_history(fs, "create_file", path);
        return true;
    }

    return false;
}

bool filesystem_delete_file(FileSystem* fs, const char* path) {
    if (!fs || !path) {
        return false;
    }

    Inode* inode = filesystem_get_inode_by_path(fs, path);
    if (!inode || inode->is_directory) {
        return false;
    }

    // Free all blocks
    for (int i = 0; i < inode->block_count; i++) {
        filesystem_free_block(fs, inode->block_numbers[i]);
    }

    // Remove inode from array
    for (int i = 0; i < fs->inode_count; i++) {
        if (fs->inodes[i] == inode) {
            inode_destroy(inode);
            // Shift remaining inodes
            for (int j = i; j < fs->inode_count - 1; j++) {
                fs->inodes[j] = fs->inodes[j + 1];
            }
            fs->inode_count--;
            break;
        }
    }

    filesystem_save_state_to_history(fs, "delete_file", path);
    return true;
}

bool filesystem_write_file(FileSystem* fs, const char* path, const uint8_t* data, size_t data_size) {
    if (!fs || !path || !data) {
        return false;
    }

    Inode* inode = filesystem_get_inode_by_path(fs, path);
    if (!inode || inode->is_directory) {
        return false;
    }

    // Free existing blocks
    for (int i = 0; i < inode->block_count; i++) {
        filesystem_free_block(fs, inode->block_numbers[i]);
    }
    inode->block_count = 0;

    // Write data to blocks
    size_t offset = 0;
    while (offset < data_size) {
        int block_number = filesystem_allocate_block(fs);
        if (block_number < 0) {
            // Out of space - free what we allocated
            for (int i = 0; i < inode->block_count; i++) {
                filesystem_free_block(fs, inode->block_numbers[i]);
            }
            inode->block_count = 0;
            return false;
        }

        Block* block = fs->blocks[block_number];
        size_t bytes_written = block_write_data(block, data + offset,
                                                data_size - offset, 0);
        block->inode_number = inode->inode_number;
        inode_add_block(inode, block_number);
        offset += bytes_written;
    }

    inode_update_size(inode, data_size);
    inode_update_accessed_time(inode);

    filesystem_save_state_to_history(fs, "write_file", path);
    return true;
}

uint8_t* filesystem_read_file(FileSystem* fs, const char* path, size_t* data_size) {
    if (!fs || !path || !data_size) {
        return NULL;
    }

    Inode* inode = filesystem_get_inode_by_path(fs, path);
    if (!inode || inode->is_directory) {
        return NULL;
    }

    inode_update_accessed_time(inode);

    uint8_t* data = (uint8_t*)malloc(inode->size);
    if (!data) {
        return NULL;
    }

    size_t offset = 0;
    for (int i = 0; i < inode->block_count && offset < inode->size; i++) {
        Block* block = fs->blocks[inode->block_numbers[i]];
        size_t bytes_to_read = fs->block_size;
        if (offset + bytes_to_read > inode->size) {
            bytes_to_read = inode->size - offset;
        }
        block_read_data(block, data + offset, bytes_to_read, 0);
        offset += bytes_to_read;
    }

    *data_size = inode->size;
    return data;
}

bool filesystem_create_directory(FileSystem* fs, const char* path) {
    if (!fs || !path) {
        return false;
    }

    // Extract directory and dirname
    char* path_copy = strdup(path);
    char* last_slash = strrchr(path_copy, '/');
    char* dirname;
    char* parent_path;

    if (last_slash) {
        *last_slash = '\0';
        parent_path = path_copy;
        dirname = last_slash + 1;
    } else {
        parent_path = NULL;
        dirname = path_copy;
    }

    // Get parent directory
    Inode* parent = NULL;
    if (parent_path && strlen(parent_path) > 0) {
        parent = filesystem_get_inode_by_path(fs, parent_path);
    } else {
        parent = fs->inodes[fs->current_directory];
    }

    if (!parent || !parent->is_directory) {
        free(path_copy);
        return false;
    }

    // Check if directory already exists
    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (inode && inode->parent_inode == parent->inode_number &&
            strcmp(inode->name, dirname) == 0) {
            free(path_copy);
            return false;
        }
    }

    // Create new directory inode
    Inode* dir_inode = filesystem_create_inode(fs, true, dirname, parent->inode_number);
    free(path_copy);

    if (dir_inode) {
        filesystem_save_state_to_history(fs, "create_directory", path);
        return true;
    }

    return false;
}

static int get_directory_entries(FileSystem* fs, Inode* dir_inode, Inode*** entries) {
    if (!fs || !dir_inode || !dir_inode->is_directory) {
        return 0;
    }

    int count = 0;
    *entries = (Inode**)malloc(fs->inode_count * sizeof(Inode*));

    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (inode && inode->parent_inode == dir_inode->inode_number) {
            (*entries)[count++] = inode;
        }
    }

    return count;
}

bool filesystem_delete_directory(FileSystem* fs, const char* path, bool recursive) {
    if (!fs || !path) {
        return false;
    }

    Inode* inode = filesystem_get_inode_by_path(fs, path);
    if (!inode || !inode->is_directory) {
        return false;
    }

    // Cannot delete root
    if (inode->inode_number == 0) {
        return false;
    }

    // Get all entries
    Inode** entries = NULL;
    int entry_count = get_directory_entries(fs, inode, &entries);

    if (entry_count > 0 && !recursive) {
        free(entries);
        return false;  // Directory not empty
    }

    // Delete all entries recursively
    for (int i = 0; i < entry_count; i++) {
        char* entry_path = filesystem_get_path_by_inode(fs, entries[i]);
        if (entry_path) {
            if (entries[i]->is_directory) {
                filesystem_delete_directory(fs, entry_path, true);
            } else {
                filesystem_delete_file(fs, entry_path);
            }
            free(entry_path);
        }
    }
    free(entries);

    // Free all blocks
    for (int i = 0; i < inode->block_count; i++) {
        filesystem_free_block(fs, inode->block_numbers[i]);
    }

    // Remove inode from array
    for (int i = 0; i < fs->inode_count; i++) {
        if (fs->inodes[i] == inode) {
            inode_destroy(inode);
            // Shift remaining inodes
            for (int j = i; j < fs->inode_count - 1; j++) {
                fs->inodes[j] = fs->inodes[j + 1];
            }
            fs->inode_count--;
            break;
        }
    }

    filesystem_save_state_to_history(fs, "delete_directory", path);
    return true;
}

bool filesystem_change_directory(FileSystem* fs, const char* path) {
    if (!fs || !path) {
        return false;
    }

    // Handle special cases
    if (strcmp(path, ".") == 0 || strcmp(path, "./") == 0) {
        return true;  // Stay in current directory
    }

    if (strcmp(path, "..") == 0 || strcmp(path, "../") == 0) {
        // Go to parent directory
        Inode* current = fs->inodes[fs->current_directory];
        if (current->inode_number == 0) {
            return true;  // Already at root
        }
        if (current->parent_inode >= 0 && current->parent_inode < fs->inode_count) {
            Inode* parent = fs->inodes[current->parent_inode];
            if (parent && parent->is_directory) {
                fs->current_directory = parent->inode_number;
                return true;
            }
        }
        return false;
    }

    // Handle relative paths starting with ../
    if (strncmp(path, "../", 3) == 0) {
        Inode* current = fs->inodes[fs->current_directory];
        char* path_copy = strdup(path);
        char* parts[100];
        int part_count = 0;
        split_path(path_copy, parts, &part_count);

        for (int i = 0; i < part_count; i++) {
            if (strcmp(parts[i], "..") == 0) {
                if (current->inode_number == 0) {
                    continue;  // Already at root
                }
                if (current->parent_inode >= 0 && current->parent_inode < fs->inode_count) {
                    current = fs->inodes[current->parent_inode];
                    if (!current || !current->is_directory) {
                        free_path_parts(parts, part_count);
                        free(path_copy);
                        return false;
                    }
                }
            } else if (parts[i] && strlen(parts[i]) > 0 && strcmp(parts[i], ".") != 0) {
                // Navigate to subdirectory
                bool found = false;
                for (int j = 0; j < fs->inode_count; j++) {
                    Inode* inode = fs->inodes[j];
                    if (inode && inode->parent_inode == current->inode_number &&
                        strcmp(inode->name, parts[i]) == 0 && inode->is_directory) {
                        current = inode;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    free_path_parts(parts, part_count);
                    free(path_copy);
                    return false;
                }
            }
        }

        fs->current_directory = current->inode_number;
        free_path_parts(parts, part_count);
        free(path_copy);
        return true;
    }

    // Handle normal path resolution
    Inode* inode = filesystem_get_inode_by_path(fs, path);
    if (!inode || !inode->is_directory) {
        return false;
    }

    fs->current_directory = inode->inode_number;
    return true;
}

char* filesystem_get_current_path(FileSystem* fs) {
    if (!fs) {
        return NULL;
    }

    Inode* current = fs->inodes[fs->current_directory];
    return filesystem_get_path_by_inode(fs, current);
}

DirectoryEntry* filesystem_list_directory(FileSystem* fs, const char* path, int* count) {
    if (!fs || !count) {
        return NULL;
    }

    Inode* dir_inode = NULL;
    if (!path || strcmp(path, ".") == 0) {
        dir_inode = fs->inodes[fs->current_directory];
    } else {
        dir_inode = filesystem_get_inode_by_path(fs, path);
    }

    if (!dir_inode || !dir_inode->is_directory) {
        *count = 0;
        return NULL;
    }

    Inode** entries = NULL;
    int entry_count = get_directory_entries(fs, dir_inode, &entries);

    DirectoryEntry* result = (DirectoryEntry*)malloc(entry_count * sizeof(DirectoryEntry));
    if (!result) {
        free(entries);
        *count = 0;
        return NULL;
    }

    for (int i = 0; i < entry_count; i++) {
        strncpy(result[i].name, entries[i]->name, MAX_NAME_LENGTH - 1);
        result[i].name[MAX_NAME_LENGTH - 1] = '\0';
        result[i].is_directory = entries[i]->is_directory;
    }

    free(entries);
    *count = entry_count;
    return result;
}

DiskUsage filesystem_get_disk_usage(FileSystem* fs) {
    DiskUsage usage = {};

    if (!fs) {
        return usage;
    }

    usage.total_blocks = fs->total_blocks;
    usage.used_blocks = fs->total_blocks - fs->free_block_count;
    usage.free_blocks = fs->free_block_count;
    usage.block_size = fs->block_size;
    usage.total_size = fs->total_blocks * fs->block_size;
    usage.used_size = usage.used_blocks * fs->block_size;
    usage.free_size = usage.free_blocks * fs->block_size;

    // Count files and directories
    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (inode) {
            if (inode->is_directory) {
                usage.directory_count++;
            } else {
                usage.file_count++;
                usage.total_file_size += inode->size;
            }
        }
    }

    if (usage.total_blocks > 0) {
        usage.usage_percent = (double)usage.used_blocks / usage.total_blocks * 100.0;
    }

    return usage;
}

// Helper function to build directory tree recursively
static DirectoryTreeNode* build_directory_tree(FileSystem* fs, int inode_num) {
    if (inode_num < 0 || inode_num >= fs->inode_count || !fs->inodes[inode_num]) {
        return NULL;
    }

    Inode* inode = fs->inodes[inode_num];
    DirectoryTreeNode* node = (DirectoryTreeNode*)calloc(1, sizeof(DirectoryTreeNode));
    if (!node) {
        return NULL;
    }

    node->inode = inode_num;
    strncpy(node->name, inode->name, MAX_NAME_LENGTH - 1);
    node->name[MAX_NAME_LENGTH - 1] = '\0';
    strcpy(node->type, inode->is_directory ? "DIR" : "FILE");
    node->size = inode->size;
    node->block_count = inode->block_count;

    // Copy block numbers
    if (inode->block_count > 0) {
        node->blocks = (int*)malloc(inode->block_count * sizeof(int));
        if (node->blocks) {
            memcpy(node->blocks, inode->block_numbers, inode->block_count * sizeof(int));
        }
    }

    // Build children if directory
    if (inode->is_directory) {
        int child_count = 0;
        DirectoryTreeNode** children = (DirectoryTreeNode**)malloc(fs->inode_count * sizeof(DirectoryTreeNode*));

        for (int i = 0; i < fs->inode_count; i++) {
            Inode* child = fs->inodes[i];
            if (child && child->parent_inode == inode_num) {
                DirectoryTreeNode* child_node = build_directory_tree(fs, child->inode_number);
                if (child_node) {
                    children[child_count++] = child_node;
                }
            }
        }

        node->children = children;
        node->children_count = child_count;
    }

    return node;
}

// Helper function to free directory tree
static void free_directory_tree(DirectoryTreeNode* node) {
    if (!node) {
        return;
    }

    if (node->blocks) {
        free(node->blocks);
    }

    if (node->children) {
        for (int i = 0; i < node->children_count; i++) {
            free_directory_tree(node->children[i]);
        }
        free(node->children);
    }

    free(node);
}

DetailedDiskUsage* filesystem_get_detailed_disk_usage(FileSystem* fs) {
    if (!fs) {
        return NULL;
    }

    DetailedDiskUsage* details = (DetailedDiskUsage*)calloc(1, sizeof(DetailedDiskUsage));
    if (!details) {
        return NULL;
    }

    // Get summary
    details->summary = filesystem_get_disk_usage(fs);

    // Allocate inode details array
    details->inode_count = fs->inode_count;
    details->inodes = (InodeDetail*)calloc(fs->inode_count, sizeof(InodeDetail));
    if (!details->inodes) {
        free(details);
        return NULL;
    }

    // Build inode details
    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (!inode) {
            continue;
        }

        InodeDetail* detail = &details->inodes[i];
        detail->inode_number = inode->inode_number;
        strncpy(detail->name, inode->name, MAX_NAME_LENGTH - 1);
        detail->name[MAX_NAME_LENGTH - 1] = '\0';
        strcpy(detail->type, inode->is_directory ? "DIRECTORY" : "FILE");

        char* path = filesystem_get_path_by_inode(fs, inode);
        if (path) {
            strncpy(detail->path, path, MAX_PATH_LENGTH - 1);
            detail->path[MAX_PATH_LENGTH - 1] = '\0';
            free(path);
        }

        detail->parent_inode = inode->parent_inode;
        if (inode->parent_inode >= 0 && inode->parent_inode < fs->inode_count) {
            Inode* parent = fs->inodes[inode->parent_inode];
            if (parent) {
                strncpy(detail->parent_name, parent->name, MAX_NAME_LENGTH - 1);
                detail->parent_name[MAX_NAME_LENGTH - 1] = '\0';
            }
        } else {
            strcpy(detail->parent_name, "ROOT");
        }

        detail->size = inode->size;
        detail->block_count = inode->block_count;
        memcpy(detail->block_numbers, inode->block_numbers, inode->block_count * sizeof(int));
        detail->link_count = inode->link_count;
        detail->created_at = inode->created_at;
        detail->modified_at = inode->modified_at;
        detail->accessed_at = inode->accessed_at;
        snprintf(detail->permissions, sizeof(detail->permissions), "%o", (unsigned int)inode->permissions);

        // Build block details
        if (inode->block_count > 0) {
            detail->block_details = (BlockDetail*)malloc(inode->block_count * sizeof(BlockDetail));
            detail->block_detail_count = inode->block_count;

            size_t cumulative_size = 0;
            for (int j = 0; j < inode->block_count; j++) {
                BlockDetail* bd = &detail->block_details[j];
                bd->block_number = inode->block_numbers[j];
                bd->block_size = fs->block_size;

                if (j == inode->block_count - 1) {
                    // Last block: use remaining size
                    bd->data_size = inode->size - cumulative_size;
                } else {
                    // Full block
                    bd->data_size = fs->block_size;
                }

                cumulative_size += bd->data_size;
                bd->utilization = (bd->block_size > 0) ?
                    ((double)bd->data_size / bd->block_size * 100.0) : 0.0;
            }
        }

        // Build children list
        int child_count = 0;
        ChildInfo* children = (ChildInfo*)malloc(fs->inode_count * sizeof(ChildInfo));

        for (int j = 0; j < fs->inode_count; j++) {
            Inode* child = fs->inodes[j];
            if (child && child->parent_inode == inode->inode_number) {
                children[child_count].inode = child->inode_number;
                strncpy(children[child_count].name, child->name, MAX_NAME_LENGTH - 1);
                children[child_count].name[MAX_NAME_LENGTH - 1] = '\0';
                strcpy(children[child_count].type, child->is_directory ? "DIR" : "FILE");
                child_count++;
            }
        }

        detail->children = children;
        detail->children_count = child_count;
    }

    // Build block allocation map
    details->block_allocation_map = (BlockAllocationInfo*)calloc(fs->total_blocks, sizeof(BlockAllocationInfo));
    if (!details->block_allocation_map) {
        filesystem_free_detailed_disk_usage(details);
        return NULL;
    }

    for (int i = 0; i < fs->total_blocks; i++) {
        Block* block = fs->blocks[i];
        if (block && block->used) {
            details->block_allocation_map[i].used = true;
            details->block_allocation_map[i].inode_number = block->inode_number;
            if (block->inode_number >= 0 && block->inode_number < fs->inode_count) {
                Inode* owner = fs->inodes[block->inode_number];
                if (owner) {
                    strncpy(details->block_allocation_map[i].inode_name, owner->name, MAX_NAME_LENGTH - 1);
                    details->block_allocation_map[i].inode_name[MAX_NAME_LENGTH - 1] = '\0';
                }
            }
        } else {
            details->block_allocation_map[i].used = false;
            details->block_allocation_map[i].inode_number = -1;
        }
    }

    // Build directory tree
    details->directory_tree = build_directory_tree(fs, 0);

    // Build block utilization
    int util_count = 0;
    BlockUtilization* utilizations = (BlockUtilization*)malloc(fs->inode_count * sizeof(BlockUtilization));

    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (inode && inode->block_count > 0) {
            size_t total_allocated = inode->block_count * fs->block_size;
            double utilization = (total_allocated > 0) ?
                ((double)inode->size / total_allocated * 100.0) : 0.0;

            utilizations[util_count].inode = inode->inode_number;
            strncpy(utilizations[util_count].name, inode->name, MAX_NAME_LENGTH - 1);
            utilizations[util_count].name[MAX_NAME_LENGTH - 1] = '\0';
            utilizations[util_count].file_size = inode->size;
            utilizations[util_count].blocks_allocated = inode->block_count;
            utilizations[util_count].space_allocated = total_allocated;
            utilizations[util_count].utilization_percent = utilization;
            utilizations[util_count].wasted_space = total_allocated - inode->size;
            util_count++;
        }
    }

    details->block_utilization = utilizations;
    details->block_utilization_count = util_count;

    // Build free and used blocks lists
    details->free_blocks_count = fs->free_block_count;
    details->free_blocks_list = (int*)malloc(fs->free_block_count * sizeof(int));
    if (details->free_blocks_list) {
        memcpy(details->free_blocks_list, fs->free_blocks, fs->free_block_count * sizeof(int));
        // Sort
        for (int i = 0; i < fs->free_block_count - 1; i++) {
            for (int j = i + 1; j < fs->free_block_count; j++) {
                if (details->free_blocks_list[i] > details->free_blocks_list[j]) {
                    int temp = details->free_blocks_list[i];
                    details->free_blocks_list[i] = details->free_blocks_list[j];
                    details->free_blocks_list[j] = temp;
                }
            }
        }
    }

    // Build used blocks list
    int used_count = 0;
    int* used_blocks = (int*)malloc(fs->total_blocks * sizeof(int));
    for (int i = 0; i < fs->total_blocks; i++) {
        if (fs->blocks[i] && fs->blocks[i]->used) {
            used_blocks[used_count++] = i;
        }
    }
    details->used_blocks_list = used_blocks;
    details->used_blocks_count = used_count;

    return details;
}

void filesystem_free_detailed_disk_usage(DetailedDiskUsage* details) {
    if (!details) {
        return;
    }

    if (details->inodes) {
        for (int i = 0; i < details->inode_count; i++) {
            if (details->inodes[i].block_details) {
                free(details->inodes[i].block_details);
            }
            if (details->inodes[i].children) {
                free(details->inodes[i].children);
            }
        }
        free(details->inodes);
    }

    if (details->block_allocation_map) {
        free(details->block_allocation_map);
    }

    if (details->directory_tree) {
        free_directory_tree(details->directory_tree);
    }

    if (details->block_utilization) {
        free(details->block_utilization);
    }

    if (details->free_blocks_list) {
        free(details->free_blocks_list);
    }

    if (details->used_blocks_list) {
        free(details->used_blocks_list);
    }

    free(details);
}

void filesystem_save_state_to_history(FileSystem* fs, const char* operation, const char* details) {
    // Simplified history - just track operation and details
    // Full state saving would require serialization
    (void)fs;
    (void)operation;
    (void)details;
    // TODO: Implement full history saving
}

bool filesystem_restore_from_history(FileSystem* fs, int index) {
    (void)fs;
    (void)index;
    // TODO: Implement history restoration
    return false;
}

int filesystem_get_history_count(FileSystem* fs) {
    if (!fs) {
        return 0;
    }
    return fs->history_count;
}

// Simple binary persistence (can be enhanced with JSON-like format)
bool filesystem_save_to_disk(FileSystem* fs) {
    if (!fs) {
        return false;
    }

    FILE* file = fopen(fs->storage_path, "wb");
    if (!file) {
        return false;
    }

    // Write header
    fwrite(&fs->total_blocks, sizeof(int), 1, file);
    fwrite(&fs->block_size, sizeof(size_t), 1, file);
    fwrite(&fs->next_inode_number, sizeof(int), 1, file);
    fwrite(&fs->current_directory, sizeof(int), 1, file);
    fwrite(&fs->inode_count, sizeof(int), 1, file);
    fwrite(&fs->free_block_count, sizeof(int), 1, file);

    // Write inodes
    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = fs->inodes[i];
        if (inode) {
            fwrite(inode, sizeof(Inode), 1, file);
        }
    }

    // Write free blocks list
    fwrite(fs->free_blocks, sizeof(int), fs->free_block_count, file);

    // Write blocks (only used ones)
    for (int i = 0; i < fs->total_blocks; i++) {
        Block* block = fs->blocks[i];
        if (block && block->used) {
            int block_num = i;
            fwrite(&block_num, sizeof(int), 1, file);
            fwrite(&block->block_size, sizeof(size_t), 1, file);
            fwrite(&block->used, sizeof(bool), 1, file);
            fwrite(&block->inode_number, sizeof(int), 1, file);
            fwrite(block->data, sizeof(uint8_t), block->block_size, file);
        }
    }

    // Mark end of blocks
    int end_marker = -1;
    fwrite(&end_marker, sizeof(int), 1, file);

    fclose(file);
    return true;
}

bool filesystem_load_from_disk(FileSystem* fs) {
    if (!fs) {
        return false;
    }

    FILE* file = fopen(fs->storage_path, "rb");
    if (!file) {
        return false;
    }

    // Read header
    fread(&fs->total_blocks, sizeof(int), 1, file);
    fread(&fs->block_size, sizeof(size_t), 1, file);
    fread(&fs->next_inode_number, sizeof(int), 1, file);
    fread(&fs->current_directory, sizeof(int), 1, file);
    fread(&fs->inode_count, sizeof(int), 1, file);
    fread(&fs->free_block_count, sizeof(int), 1, file);

    // Read inodes
    for (int i = 0; i < fs->inode_count; i++) {
        Inode* inode = (Inode*)malloc(sizeof(Inode));
        fread(inode, sizeof(Inode), 1, file);
        fs->inodes[i] = inode;
    }

    // Read free blocks list
    fs->free_blocks = (int*)realloc(fs->free_blocks, fs->free_block_count * sizeof(int));
    fread(fs->free_blocks, sizeof(int), fs->free_block_count, file);

    // Read blocks
    int block_num;
    while (fread(&block_num, sizeof(int), 1, file) == 1 && block_num >= 0) {
        size_t block_size;
        bool used;
        int inode_number;

        fread(&block_size, sizeof(size_t), 1, file);
        fread(&used, sizeof(bool), 1, file);
        fread(&inode_number, sizeof(int), 1, file);

        if (block_num < fs->total_blocks && fs->blocks[block_num]) {
            Block* block = fs->blocks[block_num];
            block->used = used;
            block->inode_number = inode_number;
            fread(block->data, sizeof(uint8_t), block->block_size, file);
        }
    }

    fclose(file);
    return true;
}
