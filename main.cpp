#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cli.h"

int main(int argc, char* argv[]) {
    const char* storage_path = "filesystem.dat";

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--storage") == 0 || strcmp(argv[i], "-s") == 0) {
            if (i + 1 < argc) {
                storage_path = argv[++i];
            }
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("File System Simulator\n");
            printf("Usage: %s [--storage <path>]\n", argv[0]);
            printf("\nOptions:\n");
            printf("  --storage, -s <path>  Path to storage file (default: filesystem.dat)\n");
            printf("  --help, -h            Show this help message\n");
            return 0;
        }
    }

    FileSystemCLI* cli = cli_create(storage_path);
    if (!cli) {
        fprintf(stderr, "Failed to create file system CLI.\n");
        return 1;
    }

    cli_run_interactive(cli);
    cli_destroy(cli);

    return 0;
}
