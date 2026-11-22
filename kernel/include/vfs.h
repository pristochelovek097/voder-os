/* Voder OS - Virtual File System Interface */

#ifndef _VFS_H
#define _VFS_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* File types */
#define VFS_FILE        0x01
#define VFS_DIRECTORY   0x02
#define VFS_CHARDEVICE  0x03
#define VFS_BLOCKDEVICE 0x04
#define VFS_PIPE        0x05
#define VFS_SYMLINK     0x06
#define VFS_MOUNTPOINT  0x08

/* File permissions */
#define VFS_READ        0x01
#define VFS_WRITE       0x02
#define VFS_EXECUTE     0x04

/* Seek modes */
#define SEEK_SET        0
#define SEEK_CUR        1
#define SEEK_END        2

/* Maximum path length */
#define VFS_MAX_PATH    256
#define VFS_MAX_NAME    64

/* Maximum open files per process */
#define VFS_MAX_OPEN_FILES  256

/* Forward declarations */
struct vfs_node;
struct dirent;

/* File operations function pointers */
typedef int64_t (*vfs_read_t)(struct vfs_node *node, uint64_t offset, uint64_t size, uint8_t *buffer);
typedef int64_t (*vfs_write_t)(struct vfs_node *node, uint64_t offset, uint64_t size, uint8_t *buffer);
typedef void (*vfs_open_t)(struct vfs_node *node);
typedef void (*vfs_close_t)(struct vfs_node *node);
typedef struct dirent *(*vfs_readdir_t)(struct vfs_node *node, uint64_t index);
typedef struct vfs_node *(*vfs_finddir_t)(struct vfs_node *node, const char *name);

/* VFS node structure */
typedef struct vfs_node {
    char name[VFS_MAX_NAME];        /* Node name */
    uint32_t type;                  /* File type (VFS_FILE, VFS_DIRECTORY, etc.) */
    uint32_t permissions;           /* Permission flags */
    uint32_t uid;                   /* User ID */
    uint32_t gid;                   /* Group ID */
    uint64_t size;                  /* File size in bytes */
    uint64_t inode;                 /* Inode number */
    uint64_t impl;                  /* Implementation-defined field */
    
    /* File operations */
    vfs_read_t read;
    vfs_write_t write;
    vfs_open_t open;
    vfs_close_t close;
    vfs_readdir_t readdir;
    vfs_finddir_t finddir;
    
    struct vfs_node *ptr;           /* Used for symlinks and mountpoints */
} vfs_node_t;

/* Directory entry structure */
typedef struct dirent {
    char name[VFS_MAX_NAME];        /* Entry name */
    uint64_t inode;                 /* Inode number */
} dirent_t;

/* File descriptor structure */
typedef struct {
    vfs_node_t *node;               /* VFS node */
    uint64_t position;              /* Current position in file */
    uint32_t flags;                 /* Open flags */
    bool in_use;                    /* Is this FD in use? */
} file_descriptor_t;

/* VFS initialization */
void vfs_init(void);

/* File operations */
int64_t vfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer);
int64_t vfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer);
void vfs_open(vfs_node_t *node, uint32_t flags);
void vfs_close(vfs_node_t *node);
dirent_t *vfs_readdir(vfs_node_t *node, uint64_t index);
vfs_node_t *vfs_finddir(vfs_node_t *node, const char *name);

/* Path resolution */
vfs_node_t *vfs_resolve_path(const char *path);
vfs_node_t *vfs_get_root(void);
void vfs_set_root(vfs_node_t *root);

/* File descriptor operations */
int vfs_open_fd(const char *path, uint32_t flags);
int64_t vfs_read_fd(int fd, uint8_t *buffer, uint64_t size);
int64_t vfs_write_fd(int fd, const uint8_t *buffer, uint64_t size);
int64_t vfs_seek_fd(int fd, int64_t offset, int whence);
void vfs_close_fd(int fd);

/* Mount operations */
int vfs_mount(const char *path, vfs_node_t *node);
int vfs_unmount(const char *path);

#endif /* _VFS_H */
