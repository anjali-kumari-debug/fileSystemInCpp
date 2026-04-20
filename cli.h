#ifndef CLI_H
#define CLI_H

#include "filesystem.h"

typedef struct {
    FileSystem* fs;
} FileSystemCLI;

FileSystemCLI* cli_create(const char* storage_path);
void cli_destroy(FileSystemCLI* cli);
void cli_run_interactive(FileSystemCLI* cli);

#endif // CLI_H
