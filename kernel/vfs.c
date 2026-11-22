/* Voder OS - Virtual File System Implementation */

#include "include/vfs.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* External functions */
extern void serial_write(const char *str);

/* String functions */
static int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(unsigned char *)s1 - *(unsigned char *)s2;
}

/* Root filesystem node */
static vfs_node_t *vfs_root = NULL;

/* File descriptor table */
static file_descriptor_t fd_table[VFS_MAX_OPEN_FILES];

/* Initialize VFS */
void vfs_init(void) {
    serial_write("[VFS] Initializing Virtual File System...\n");
    
    /* Initialize file descriptor table */
    for (int i = 0; i < VFS_MAX_OPEN_FILES; i++) {
        fd_table[i].node = NULL;
        fd_table[i].position = 0;
        fd_table[i].flags = 0;
        fd_table[i].in_use = false;
    }
    
    /* Root will be set up by initrd or ramfs */
    vfs_root = NULL;
    
    serial_write("[VFS] VFS initialized\n");
}

/* Get root node */
vfs_node_t *vfs_get_root(void) {
    return vfs_root;
}

/* Set root node (called by filesystem driver) */
void vfs_set_root(vfs_node_t *root) {
    vfs_root = root;
    serial_write("[VFS] Root filesystem mounted\n");
}

/* Read from VFS node */
int64_t vfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer) {
    if (!node || !buffer) {
        return -1;
    }
    
    if (node->read) {
        return node->read(node, offset, size, buffer);
    }
    
    return -1;
}

/* Write to VFS node */
int64_t vfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer) {
    if (!node || !buffer) {
        return -1;
    }
    
    if (node->write) {
        return node->write(node, offset, size, buffer);
    }
    
    return -1;
}

/* Open VFS node */
void vfs_open(vfs_node_t *node, uint32_t flags) {
    (void)flags;
    if (!node) {
        return;
    }
    
    if (node->open) {
        node->open(node);
    }
}

/* Close VFS node */
void vfs_close(vfs_node_t *node) {
    if (!node) {
        return;
    }
    
    if (node->close) {
        node->close(node);
    }
}

/* Read directory entry */
dirent_t *vfs_readdir(vfs_node_t *node, uint64_t index) {
    if (!node || (node->type & VFS_DIRECTORY) == 0) {
        return NULL;
    }
    
    if (node->readdir) {
        return node->readdir(node, index);
    }
    
    return NULL;
}

/* Find entry in directory */
vfs_node_t *vfs_finddir(vfs_node_t *node, const char *name) {
    if (!node || !name || (node->type & VFS_DIRECTORY) == 0) {
        return NULL;
    }
    
    if (node->finddir) {
        return node->finddir(node, name);
    }
    
    return NULL;
}

/* Resolve path to VFS node */
vfs_node_t *vfs_resolve_path(const char *path) {
    if (!path || !vfs_root) {
        return NULL;
    }
    
    /* Handle root directory */
    if (strcmp(path, "/") == 0) {
        return vfs_root;
    }
    
    /* Start from root */
    vfs_node_t *current = vfs_root;
    
    /* Skip leading slash */
    if (path[0] == '/') {
        path++;
    }
    
    /* Parse path components */
    char component[VFS_MAX_NAME];
    size_t comp_idx = 0;
    
    while (*path) {
        if (*path == '/') {
            /* End of component */
            if (comp_idx > 0) {
                component[comp_idx] = '\0';
                current = vfs_finddir(current, component);
                if (!current) {
                    return NULL;
                }
                if (current->type & VFS_MOUNTPOINT && current->ptr) {
                    current = current->ptr;
                }
                comp_idx = 0;
            }
            path++;
        } else {
            /* Add character to component */
            if (comp_idx < VFS_MAX_NAME - 1) {
                component[comp_idx++] = *path;
            }
            path++;
        }
    }
    
    /* Handle last component */
    if (comp_idx > 0) {
        component[comp_idx] = '\0';
        current = vfs_finddir(current, component);
    }
    
    if (current && (current->type & VFS_MOUNTPOINT) && current->ptr) {
        current = current->ptr;
    }
    
    return current;
}

/* Open file and return file descriptor */
int vfs_open_fd(const char *path, uint32_t flags) {
    /* Find free file descriptor */
    int fd = -1;
    for (int i = 3; i < VFS_MAX_OPEN_FILES; i++) {  /* Reserve 0,1,2 for stdin/stdout/stderr */
        if (!fd_table[i].in_use) {
            fd = i;
            break;
        }
    }
    
    if (fd == -1) {
        return -1;  /* No free descriptors */
    }
    
    /* Resolve path */
    vfs_node_t *node = vfs_resolve_path(path);
    if (!node) {
        return -1;  /* File not found */
    }
    
    /* Open node */
    vfs_open(node, flags);
    
    /* Set up file descriptor */
    fd_table[fd].node = node;
    fd_table[fd].position = 0;
    fd_table[fd].flags = flags;
    fd_table[fd].in_use = true;
    
    return fd;
}

/* Read from file descriptor */
int64_t vfs_read_fd(int fd, uint8_t *buffer, uint64_t size) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].in_use) {
        return -1;
    }
    
    file_descriptor_t *file = &fd_table[fd];
    int64_t bytes_read = vfs_read(file->node, file->position, size, buffer);
    
    if (bytes_read > 0) {
        file->position += bytes_read;
    }
    
    return bytes_read;
}

/* Write to file descriptor */
int64_t vfs_write_fd(int fd, const uint8_t *buffer, uint64_t size) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].in_use) {
        return -1;
    }
    
    file_descriptor_t *file = &fd_table[fd];
    int64_t bytes_written = vfs_write(file->node, file->position, size, (uint8_t *)buffer);
    
    if (bytes_written > 0) {
        file->position += bytes_written;
    }
    
    return bytes_written;
}

/* Seek in file */
int64_t vfs_seek_fd(int fd, int64_t offset, int whence) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].in_use) {
        return -1;
    }
    
    file_descriptor_t *file = &fd_table[fd];
    
    switch (whence) {
        case SEEK_SET:
            file->position = offset;
            break;
        case SEEK_CUR:
            file->position += offset;
            break;
        case SEEK_END:
            file->position = file->node->size + offset;
            break;
        default:
            return -1;
    }
    
    return file->position;
}

/* Close file descriptor */
void vfs_close_fd(int fd) {
    if (fd < 0 || fd >= VFS_MAX_OPEN_FILES || !fd_table[fd].in_use) {
        return;
    }
    
    vfs_close(fd_table[fd].node);
    fd_table[fd].node = NULL;
    fd_table[fd].position = 0;
    fd_table[fd].flags = 0;
    fd_table[fd].in_use = false;
}

/* Mount filesystem at path */
int vfs_mount(const char *path, vfs_node_t *node) {
    if (!path || !node) {
        return -1;
    }
    
    /* For now, only support mounting at root */
    if (strcmp(path, "/") == 0) {
        vfs_set_root(node);
        return 0;
    }
    
    /* TODO: Support mounting at arbitrary paths */
    return -1;
}

/* Unmount filesystem */
int vfs_unmount(const char *path) {
    (void)path;
    /* TODO: Implement unmounting */
    return -1;
}
