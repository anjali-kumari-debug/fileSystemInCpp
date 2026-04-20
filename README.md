# File System Simulator in C++

A C++ build of a file system simulator with inodes, blocks, and directory structure. Inspired by EXT4 and FAT32 file systems. This version keeps the same architecture and behavior as the C implementation, with a C++ toolchain.

## Features

- **Inode-based file system**: Each file and directory has an inode containing metadata
- **Block-based storage**: Data is stored in fixed-size blocks (default: 4KB)
- **Directory structure**: Hierarchical directory tree with parent-child relationships
- **File operations**: Create, delete, read, and write files
- **Directory operations**: Create and delete directories (with recursive option)
- **Disk usage tracking**: Monitor block usage, file sizes, and storage statistics
- **Persistent storage**: Save and load file system state to/from disk
- **History/Versioning**: Track operations and restore previous states (basic implementation)
- **Timestamp tracking**: Maintain created, modified, and accessed timestamps for all files and directories

## Building

### Prerequisites

- g++ compiler (or compatible C++ compiler)
- Make utility

### Compilation

```bash
cd /Users/ayushraj/Deep_Tech/fileSystemInCpp
make
```

This creates an executable named `filesystem`.

### Clean Build

```bash
make clean
make
```

## Usage

```bash
./filesystem
./filesystem --storage myfs.dat
```

## Notes

- Source files are now `.cpp` while headers remain `.h`.
- Runtime commands and CLI behavior are unchanged from the C version.
