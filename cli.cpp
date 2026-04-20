#include "cli.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <sys/types.h>
#include <readline/readline.h>
#include <readline/history.h>

static void show_help(void) {
    printf("\nAvailable Commands:\n\n");
    printf("  create <file>          - Create a new file\n");
    printf("  delete <file>          - Delete a file\n");
    printf("  write <file> <data>     - Write data to a file\n");
    printf("  read <file>            - Read and display file contents\n");
    printf("  ls [dir]               - List directory contents (default: current directory)\n");
    printf("  cd <dir>               - Change current directory\n");
    printf("  pwd                    - Print current working directory\n");
    printf("  du                     - Show disk usage statistics\n");
    printf("  du --detail            - Show detailed inode-block mappings\n");
    printf("  mkdir <dir>            - Create a new directory\n");
    printf("  rmdir <dir>            - Remove an empty directory\n");
    printf("  rmdir <dir> -r         - Remove directory recursively\n");
    printf("  history [n]            - Show last n operations (default: 10)\n");
    printf("  restore <index>        - Restore file system from history entry\n");
    printf("  help                   - Show this help message\n");
    printf("  exit                   - Exit and save file system\n\n");
    printf("Examples:\n");
    printf("  mkdir /home\n");
    printf("  cd /home\n");
    printf("  create test.txt\n");
    printf("  write test.txt \"Hello, World!\"\n");
    printf("  read test.txt\n");
    printf("  ls\n");
    printf("  du\n");
    printf("  cd ..                  # Go to parent directory\n");
    printf("  cd .                   # Stay in current directory\n");
    printf("  pwd                    # Print current directory\n");
}

FileSystemCLI* cli_create(const char* storage_path) {
    FileSystemCLI* cli = (FileSystemCLI*)malloc(sizeof(FileSystemCLI));
    if (!cli) {
        return NULL;
    }

    cli->fs = filesystem_create(DEFAULT_TOTAL_BLOCKS, DEFAULT_BLOCK_SIZE,
                                 storage_path ? storage_path : "filesystem.dat");
    if (!cli->fs) {
        free(cli);
        return NULL;
    }

    // Try to load existing file system
    filesystem_load_from_disk(cli->fs);

    return cli;
}

void cli_destroy(FileSystemCLI* cli) {
    if (cli) {
        if (cli->fs) {
            filesystem_save_to_disk(cli->fs);
            filesystem_destroy(cli->fs);
        }
        free(cli);
    }
}

static void handle_create(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: create <file>\n");
        return;
    }

    if (filesystem_create_file(cli->fs, args[0])) {
        printf("File '%s' created successfully.\n", args[0]);
    } else {
        printf("Failed to create file '%s' (file may already exist).\n", args[0]);
    }
}

static void handle_delete(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: delete <file>\n");
        return;
    }

    if (filesystem_delete_file(cli->fs, args[0])) {
        printf("File '%s' deleted successfully.\n", args[0]);
    } else {
        printf("Failed to delete file '%s'.\n", args[0]);
    }
}

static void handle_write(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 2) {
        printf("Usage: write <file> <data>\n");
        return;
    }

    // Join remaining arguments as data
    size_t data_len = 0;
    for (int i = 1; i < argc; i++) {
        data_len += strlen(args[i]) + 1;  // +1 for space
    }

    char* data = (char*)malloc(data_len);
    if (!data) {
        printf("Memory allocation failed.\n");
        return;
    }

    strcpy(data, args[1]);
    for (int i = 2; i < argc; i++) {
        strcat(data, " ");
        strcat(data, args[i]);
    }

    // Remove quotes if present
    size_t len = strlen(data);
    if (len >= 2 && ((data[0] == '"' && data[len - 1] == '"') ||
                     (data[0] == '\'' && data[len - 1] == '\''))) {
        memmove(data, data + 1, len - 2);
        data[len - 2] = '\0';
    }

    if (filesystem_write_file(cli->fs, args[0], (uint8_t*)data, strlen(data))) {
        printf("Data written to '%s' successfully.\n", args[0]);
    } else {
        printf("Failed to write to file '%s'.\n", args[0]);
    }

    free(data);
}

static void handle_read(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: read <file>\n");
        return;
    }

    size_t data_size;
    uint8_t* data = filesystem_read_file(cli->fs, args[0], &data_size);
    if (data) {
        // Try to print as string, fallback to hex if not valid UTF-8
        printf("%.*s\n", (int)data_size, (char*)data);
        free(data);
    } else {
        printf("File '%s' not found or is a directory.\n", args[0]);
    }
}

static void handle_ls(FileSystemCLI* cli, char** args, int argc) {
    const char* path = (argc > 0) ? args[0] : ".";
    int count;
    DirectoryEntry* entries = filesystem_list_directory(cli->fs, path, &count);

    if (!entries) {
        if (count == 0) {
            printf("(empty)\n");
        } else {
            printf("Directory '%s' not found.\n", path);
        }
        return;
    }

    // Sort: directories first, then files
    for (int i = 0; i < count - 1; i++) {
        for (int j = i + 1; j < count; j++) {
            bool swap = false;
            if (entries[i].is_directory == entries[j].is_directory) {
                swap = strcmp(entries[i].name, entries[j].name) > 0;
            } else {
                swap = !entries[i].is_directory;  // Directories first
            }
            if (swap) {
                DirectoryEntry temp = entries[i];
                entries[i] = entries[j];
                entries[j] = temp;
            }
        }
    }

    for (int i = 0; i < count; i++) {
        printf("  %s%s\n", entries[i].name, entries[i].is_directory ? "/" : "");
    }

    free(entries);
}

static void handle_cd(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: cd <dir>\n");
        return;
    }

    if (filesystem_change_directory(cli->fs, args[0])) {
        char* path = filesystem_get_current_path(cli->fs);
        if (path) {
            printf("Changed to directory: %s\n", path);
            free(path);
        }
    } else {
        printf("Directory '%s' not found.\n", args[0]);
    }
}

static void handle_pwd(FileSystemCLI* cli) {
    char* path = filesystem_get_current_path(cli->fs);
    if (path) {
        printf("%s\n", path);
        free(path);
    }
}

static void print_tree(DirectoryTreeNode* node, int indent) {
    if (!node) {
        return;
    }

    for (int i = 0; i < indent; i++) {
        printf("  ");
    }

    if (strcmp(node->type, "DIR") == 0) {
        printf("📁 %s/ (Inode #%d)\n", node->name, node->inode);
    } else {
        printf("📄 %s (Inode #%d, %zu bytes", node->name, node->inode, node->size);
        if (node->block_count > 0) {
            printf(", Blocks: [");
            for (int i = 0; i < node->block_count; i++) {
                printf("%d", node->blocks[i]);
                if (i < node->block_count - 1) {
                    printf(", ");
                }
            }
            printf("]");
        }
        printf(")\n");
    }

    for (int i = 0; i < node->children_count; i++) {
        print_tree(node->children[i], indent + 1);
    }
}

static void handle_du_details(FileSystemCLI* cli) {
    DetailedDiskUsage* details = filesystem_get_detailed_disk_usage(cli->fs);
    if (!details) {
        printf("Failed to get detailed disk usage.\n");
        return;
    }

    DiskUsage summary = details->summary;

    printf("\n================================================================================\n");
    printf("DETAILED DISK USAGE REPORT - Inode-Block Mappings\n");
    printf("================================================================================\n");

    // Summary section
    printf("\n[SUMMARY]\n");
    printf("--------------------------------------------------------------------------------\n");
    printf("Total Blocks:      %d\n", summary.total_blocks);
    printf("Used Blocks:       %d\n", summary.used_blocks);
    printf("Free Blocks:       %d\n", summary.free_blocks);
    printf("Block Size:        %zu bytes\n", summary.block_size);
    printf("Total Size:        %zu bytes (%.2f MB)\n",
           summary.total_size, summary.total_size / 1024.0 / 1024.0);
    printf("Used Size:         %zu bytes (%.2f MB)\n",
           summary.used_size, summary.used_size / 1024.0 / 1024.0);
    printf("Usage:             %.2f%%\n", summary.usage_percent);
    printf("Files:             %d\n", summary.file_count);
    printf("Directories:       %d\n", summary.directory_count);

    // Inode details section
    printf("\n[INODE DETAILS]\n");
    printf("--------------------------------------------------------------------------------\n");
    for (int i = 0; i < details->inode_count; i++) {
        InodeDetail* inode_info = &details->inodes[i];
        printf("\nInode #%d: %s (%s)\n", inode_info->inode_number,
               inode_info->name, inode_info->type);
        printf("  Path:              %s\n", inode_info->path);
        printf("  Parent Inode:      %d (%s)\n", inode_info->parent_inode,
               inode_info->parent_name);
        printf("  Size:              %zu bytes\n", inode_info->size);
        printf("  Blocks Allocated:  %d blocks\n", inode_info->block_count);
        if (inode_info->block_count > 0) {
            printf("  Block Numbers:     [");
            for (int j = 0; j < inode_info->block_count; j++) {
                printf("%d", inode_info->block_numbers[j]);
                if (j < inode_info->block_count - 1) {
                    printf(", ");
                }
            }
            printf("]\n");
        }
        printf("  Link Count:        %d\n", inode_info->link_count);
        printf("  Permissions:       %s\n", inode_info->permissions);

        // Format timestamps
        char created_str[64], modified_str[64], accessed_str[64];
        struct tm* tm_info;
        tm_info = localtime(&inode_info->created_at);
        strftime(created_str, sizeof(created_str), "%Y-%m-%d %H:%M:%S", tm_info);
        tm_info = localtime(&inode_info->modified_at);
        strftime(modified_str, sizeof(modified_str), "%Y-%m-%d %H:%M:%S", tm_info);
        tm_info = localtime(&inode_info->accessed_at);
        strftime(accessed_str, sizeof(accessed_str), "%Y-%m-%d %H:%M:%S", tm_info);

        printf("  Created:           %s\n", created_str);
        printf("  Modified:          %s\n", modified_str);
        printf("  Accessed:          %s\n", accessed_str);

        if (inode_info->block_detail_count > 0) {
            printf("  Block Details:\n");
            for (int j = 0; j < inode_info->block_detail_count; j++) {
                BlockDetail* bd = &inode_info->block_details[j];
                printf("    Block %d: %zu bytes / %zu bytes (%.1f%% utilized)\n",
                       bd->block_number, bd->data_size, bd->block_size, bd->utilization);
            }
        }

        if (inode_info->children_count > 0) {
            printf("  Children (%d):\n", inode_info->children_count);
            for (int j = 0; j < inode_info->children_count; j++) {
                printf("    - %s (Inode #%d, %s)\n",
                       inode_info->children[j].name,
                       inode_info->children[j].inode,
                       inode_info->children[j].type);
            }
        }
    }

    // Block allocation map section
    printf("\n[BLOCK ALLOCATION MAP]\n");
    printf("--------------------------------------------------------------------------------\n");
    printf("Used Blocks (%d):\n", details->used_blocks_count);
    if (details->used_blocks_count > 0) {
        int display_count = (details->used_blocks_count > 50) ? 50 : details->used_blocks_count;
        for (int i = 0; i < display_count; i++) {
            int block_num = details->used_blocks_list[i];
            BlockAllocationInfo* info = &details->block_allocation_map[block_num];
            printf("  Block %4d -> Inode #%d (%s)\n",
                   block_num, info->inode_number, info->inode_name);
        }
        if (details->used_blocks_count > 50) {
            printf("  ... and %d more used blocks\n", details->used_blocks_count - 50);
        }
    } else {
        printf("  (none)\n");
    }

    printf("\nFree Blocks (%d):\n", details->free_blocks_count);
    if (details->free_blocks_count > 0) {
        int display_count = (details->free_blocks_count > 20) ? 20 : details->free_blocks_count;
        for (int i = 0; i < display_count; i++) {
            printf("%d", details->free_blocks_list[i]);
            if (i < display_count - 1) {
                printf(", ");
            }
        }
        if (details->free_blocks_count > 20) {
            printf("\n  ... and %d more free blocks\n", details->free_blocks_count - 20);
        } else {
            printf("\n");
        }
    } else {
        printf("  (none)\n");
    }

    // Block utilization section
    if (details->block_utilization_count > 0) {
        printf("\n[BLOCK UTILIZATION ANALYSIS]\n");
        printf("--------------------------------------------------------------------------------\n");
        size_t total_wasted = 0;
        for (int i = 0; i < details->block_utilization_count; i++) {
            BlockUtilization* util = &details->block_utilization[i];
            printf("Inode #%d (%s):\n", util->inode, util->name);
            printf("  File Size:        %zu bytes\n", util->file_size);
            printf("  Blocks Allocated: %d\n", util->blocks_allocated);
            printf("  Space Allocated:  %zu bytes\n", util->space_allocated);
            printf("  Utilization:      %.2f%%\n", util->utilization_percent);
            printf("  Wasted Space:     %zu bytes\n", util->wasted_space);
            total_wasted += util->wasted_space;
        }
        printf("\nTotal Wasted Space: %zu bytes (%.2f KB)\n",
               total_wasted, total_wasted / 1024.0);
    }

    // Directory tree section
    printf("\n[DIRECTORY TREE STRUCTURE]\n");
    printf("--------------------------------------------------------------------------------\n");
    if (details->directory_tree) {
        print_tree(details->directory_tree, 0);
    }

    printf("\n================================================================================\n");

    filesystem_free_detailed_disk_usage(details);
}

static void handle_du(FileSystemCLI* cli, char** args, int argc) {
    // Check for details flag
    bool show_details = false;
    for (int i = 0; i < argc; i++) {
        if (strcmp(args[i], "--detail") == 0 ||
            strcmp(args[i], "--details") == 0 ||
            strcmp(args[i], "-d") == 0 ||
            strcmp(args[i], "-details") == 0) {
            show_details = true;
            break;
        }
    }

    if (show_details) {
        handle_du_details(cli);
    } else {
        DiskUsage usage = filesystem_get_disk_usage(cli->fs);

        printf("\nDisk Usage Statistics:\n");
        printf("------------------------------------------------------------\n");
        printf("Total Blocks:      %d\n", usage.total_blocks);
        printf("Used Blocks:       %d\n", usage.used_blocks);
        printf("Free Blocks:       %d\n", usage.free_blocks);
        printf("Block Size:        %zu bytes\n", usage.block_size);
        printf("------------------------------------------------------------\n");
        printf("Total Size:        %zu bytes (%.2f MB)\n",
               usage.total_size, usage.total_size / 1024.0 / 1024.0);
        printf("Used Size:         %zu bytes (%.2f MB)\n",
               usage.used_size, usage.used_size / 1024.0 / 1024.0);
        printf("Free Size:         %zu bytes (%.2f MB)\n",
               usage.free_size, usage.free_size / 1024.0 / 1024.0);
        printf("Usage:             %.2f%%\n", usage.usage_percent);
        printf("------------------------------------------------------------\n");
        printf("Files:             %d\n", usage.file_count);
        printf("Directories:       %d\n", usage.directory_count);
        printf("Total File Size:   %zu bytes (%.2f KB)\n",
               usage.total_file_size, usage.total_file_size / 1024.0);
        printf("------------------------------------------------------------\n");
        printf("\n");
    }
}

static void handle_mkdir(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: mkdir <dir>\n");
        return;
    }

    if (filesystem_create_directory(cli->fs, args[0])) {
        printf("Directory '%s' created successfully.\n", args[0]);
    } else {
        printf("Failed to create directory '%s' (may already exist).\n", args[0]);
    }
}

static void handle_rmdir(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: rmdir <dir> [-r]\n");
        return;
    }

    bool recursive = false;
    const char* path = args[0];

    for (int i = 1; i < argc; i++) {
        if (strcmp(args[i], "-r") == 0 || strcmp(args[i], "--recursive") == 0) {
            recursive = true;
        }
    }

    if (filesystem_delete_directory(cli->fs, path, recursive)) {
        printf("Directory '%s' deleted successfully.\n", path);
    } else {
        printf("Failed to delete directory '%s' (may not be empty or doesn't exist).\n", path);
        if (!recursive) {
            printf("Use 'rmdir <dir> -r' to delete non-empty directories.\n");
        }
    }
}

static void handle_history(FileSystemCLI* cli, char** args, int argc) {
    int limit = 10;
    if (argc > 0) {
        limit = atoi(args[0]);
        if (limit <= 0) {
            limit = 10;
        }
    }

    int count = filesystem_get_history_count(cli->fs);
    printf("\nHistory: %d entries available (showing last %d)\n", count, limit);
    printf("(History restoration not yet fully implemented)\n");
}

static void handle_restore(FileSystemCLI* cli, char** args, int argc) {
    if (argc < 1) {
        printf("Usage: restore <index>\n");
        return;
    }

    int index = atoi(args[0]);
    if (filesystem_restore_from_history(cli->fs, index)) {
        printf("Restored file system from history entry %d.\n", index);
    } else {
        printf("Invalid history index: %d\n", index);
    }
}

static char** parse_command(char* line, int* argc) {
    *argc = 0;
    char** args = (char**)malloc(100 * sizeof(char*));
    if (!args) {
        return NULL;
    }

    char* token = strtok(line, " \t\n");
    while (token != NULL && *argc < 99) {
        args[*argc] = token;
        (*argc)++;
        token = strtok(NULL, " \t\n");
    }
    args[*argc] = NULL;

    return args;
}

void cli_run_interactive(FileSystemCLI* cli) {
    printf("============================================================\n");
    printf("File System Simulator - Interactive Mode\n");
    printf("============================================================\n");
    printf("Commands: create, delete, write, read, ls, cd, pwd, du, history, help, exit\n");
    printf("Type 'help' for detailed command information\n");
    printf("============================================================\n");
    printf("\n");

    while (1) {
        char* line = readline("fs> ");
        if (!line) {
            printf("\n");
            break;
        }

        // Skip empty lines
        if (strlen(line) == 0) {
            free(line);
            continue;
        }
        add_history(line);

        int argc;
        char** args = parse_command(line, &argc);
        if (!args || argc == 0) {
            free(line);
            continue;
        }

        char* cmd = args[0];

        if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "quit") == 0) {
            filesystem_save_to_disk(cli->fs);
            printf("File system saved. Goodbye!\n");
            free(args);
            free(line);
            break;
        } else if (strcmp(cmd, "help") == 0) {
            show_help();
        } else if (strcmp(cmd, "create") == 0) {
            handle_create(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "delete") == 0) {
            handle_delete(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "write") == 0) {
            handle_write(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "read") == 0) {
            handle_read(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "ls") == 0) {
            handle_ls(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "cd") == 0) {
            handle_cd(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "pwd") == 0) {
            handle_pwd(cli);
        } else if (strcmp(cmd, "du") == 0) {
            handle_du(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "mkdir") == 0) {
            handle_mkdir(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "rmdir") == 0) {
            handle_rmdir(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "history") == 0) {
            handle_history(cli, args + 1, argc - 1);
        } else if (strcmp(cmd, "restore") == 0) {
            handle_restore(cli, args + 1, argc - 1);
        } else {
            printf("Unknown command: %s. Type 'help' for available commands.\n", cmd);
        }

        free(args);
        free(line);
    }
}
