/* Voder OS - RAM Filesystem (tmpfs/ramfs) */

#include "include/vfs.h"
#include "include/procfs.h"
extern unsigned char userspace_bash_elf[];
extern unsigned int userspace_bash_elf_len;

extern unsigned char userspace_fractal_elf[];
extern unsigned int userspace_fractal_elf_len;
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* External functions */
extern void serial_write(const char *str);
extern void *kmalloc(size_t size);
extern void kfree(void *ptr);
extern size_t strlen(const char *s);

/* String functions */
static int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(unsigned char *)s1 - *(unsigned char *)s2;
}

static char *strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for (; i < n; i++) {
        dest[i] = '\0';
    }
    return dest;
}

static void *memcpy(void *dest, const void *src, size_t n) {
    uint8_t *d = dest;
    const uint8_t *s = src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

static void *memset(void *dest, int c, size_t n) {
    volatile uint8_t *d = (volatile uint8_t *)dest;
    if (dest == NULL) {
        return dest;
    }
    for (size_t i = 0; i < n; i++) {
        d[i] = (uint8_t)c;
    }
    /* Memory barrier to ensure writes complete */
    __asm__ volatile("" ::: "memory");
    return dest;
}

/* RAM filesystem node data */
typedef struct ramfs_node {
    uint8_t *data;                  /* File data */
    struct ramfs_node **children;   /* Child nodes (for directories) */
    size_t num_children;            /* Number of children */
    size_t capacity;                /* Allocated capacity for children */
} ramfs_node_t;

/* Next inode number */
static uint64_t next_inode = 1;

/* Forward declarations */
static int64_t ramfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer);
static int64_t ramfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer);
static void ramfs_open(vfs_node_t *node);
static void ramfs_close(vfs_node_t *node);
static dirent_t *ramfs_readdir(vfs_node_t *node, uint64_t index);
static vfs_node_t *ramfs_finddir(vfs_node_t *node, const char *name);

/* Simple kmalloc implementation - using static heap */
/* Use smaller heap to avoid BSS issues - 64KB should be enough for VFS */
static uint8_t ramfs_heap[65536] __attribute__((aligned(16)));  /* 64KB heap, aligned */
static size_t ramfs_heap_used = 0;
static bool heap_initialized = false;

void *kmalloc(size_t size) {
    /* Initialize heap on first use */
    if (!heap_initialized) {
        /* Touch the heap to ensure it's mapped */
        ramfs_heap[0] = 0;
        ramfs_heap[65535] = 0;
        heap_initialized = true;
    }
    
    /* Align size to 16 bytes */
    size_t aligned_size = (size + 15) & ~15;
    
    if (ramfs_heap_used + aligned_size > sizeof(ramfs_heap)) {
        return NULL;
    }
    
    void *ptr = &ramfs_heap[ramfs_heap_used];
    ramfs_heap_used += aligned_size;
    return ptr;
}

void kfree(void *ptr) {
    /* Simple allocator doesn't support freeing */
    (void)ptr;
}

/* Read from RAM file */
static int64_t ramfs_read(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer) {
    if (!node || !buffer) {
        return -1;
    }
    
    ramfs_node_t *ramfs = (ramfs_node_t *)node->impl;
    if (!ramfs || !ramfs->data) {
        return -1;
    }
    
    /* Check bounds */
    if (offset >= node->size) {
        return 0;
    }
    
    /* Adjust size if reading past end */
    if (offset + size > node->size) {
        size = node->size - offset;
    }
    
    /* Copy data */
    memcpy(buffer, ramfs->data + offset, size);
    
    return size;
}

/* Write to RAM file */
static int64_t ramfs_write(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer) {
    if (!node || !buffer) {
        return -1;
    }
    
    ramfs_node_t *ramfs = (ramfs_node_t *)node->impl;
    if (!ramfs) {
        return -1;
    }
    
    /* Allocate or expand data buffer */
    uint64_t new_size = offset + size;
    if (new_size > node->size) {
        uint8_t *new_data = kmalloc(new_size);
        if (!new_data) {
            return -1;
        }
        
        /* Copy old data */
        if (ramfs->data && node->size > 0) {
            memcpy(new_data, ramfs->data, node->size);
        }
        
        ramfs->data = new_data;
        node->size = new_size;
    }
    
    /* Copy data */
    memcpy(ramfs->data + offset, buffer, size);
    
    return size;
}

/* Open RAM file */
static void ramfs_open(vfs_node_t *node) {
    (void)node;
    /* Nothing to do */
}

/* Close RAM file */
static void ramfs_close(vfs_node_t *node) {
    (void)node;
    /* Nothing to do */
}

/* Read directory entry */
static dirent_t *ramfs_readdir(vfs_node_t *node, uint64_t index) {
    if (!node || (node->type & VFS_DIRECTORY) == 0) {
        return NULL;
    }
    
    ramfs_node_t *ramfs = (ramfs_node_t *)node->impl;
    if (!ramfs || index >= ramfs->num_children) {
        return NULL;
    }
    
    /* Allocate dirent */
    static dirent_t dirent;
    vfs_node_t *child = (vfs_node_t *)ramfs->children[index];
    
    strncpy(dirent.name, child->name, VFS_MAX_NAME);
    dirent.inode = child->inode;
    
    return &dirent;
}

/* Find entry in directory */
static vfs_node_t *ramfs_finddir(vfs_node_t *node, const char *name) {
    if (!node || !name || (node->type & VFS_DIRECTORY) == 0) {
        return NULL;
    }
    
    ramfs_node_t *ramfs = (ramfs_node_t *)node->impl;
    if (!ramfs) {
        return NULL;
    }
    
    /* Search children */
    for (size_t i = 0; i < ramfs->num_children; i++) {
        vfs_node_t *child = (vfs_node_t *)ramfs->children[i];
        if (strcmp(child->name, name) == 0) {
            return child;
        }
    }
    
    return NULL;
}

/* Create new RAM filesystem node */
__attribute__((noinline))
vfs_node_t *ramfs_create_node(const char *name, uint32_t type) {
    /* Allocate VFS node */
    vfs_node_t *node = kmalloc(sizeof(vfs_node_t));
    if (!node) {
        return NULL;
    }
    
    /* Zero out the node structure */
    memset(node, 0, sizeof(vfs_node_t));
    
    /* Allocate RAM filesystem data */
    ramfs_node_t *ramfs = kmalloc(sizeof(ramfs_node_t));
    if (!ramfs) {
        return NULL;
    }
    
    /* Zero out RAMFS data */
    memset(ramfs, 0, sizeof(ramfs_node_t));
    
    /* Initialize node - copy name manually to avoid strncpy issues */
    for (int i = 0; i < VFS_MAX_NAME && name[i]; i++) {
        node->name[i] = name[i];
    }
    node->name[VFS_MAX_NAME - 1] = '\0';
    
    node->type = type;
    node->permissions = VFS_READ | VFS_WRITE;
    node->uid = 0;
    node->gid = 0;
    node->size = 0;
    node->inode = next_inode++;
    node->impl = (uint64_t)ramfs;
    
    /* Set up operations */
    node->read = ramfs_read;
    node->write = ramfs_write;
    node->open = ramfs_open;
    node->close = ramfs_close;
    node->readdir = ramfs_readdir;
    node->finddir = ramfs_finddir;
    node->ptr = NULL;
    
    return node;
}

/* Add child to directory */
int ramfs_add_child(vfs_node_t *parent, vfs_node_t *child) {
    if (!parent || !child || (parent->type & VFS_DIRECTORY) == 0) {
        return -1;
    }
    
    ramfs_node_t *ramfs = (ramfs_node_t *)parent->impl;
    if (!ramfs) {
        return -1;
    }
    
    /* Expand children array if needed */
    if (ramfs->num_children >= ramfs->capacity) {
        size_t new_capacity = ramfs->capacity == 0 ? 4 : ramfs->capacity * 2;
        struct ramfs_node **new_children = kmalloc(new_capacity * sizeof(struct ramfs_node *));
        if (!new_children) {
            return -1;
        }
        
        /* Copy old children */
        for (size_t i = 0; i < ramfs->num_children; i++) {
            new_children[i] = ramfs->children[i];
        }
        
        ramfs->children = new_children;
        ramfs->capacity = new_capacity;
    }
    
    /* Add child */
    ramfs->children[ramfs->num_children++] = (struct ramfs_node *)child;
    
    return 0;
}

/* Удаление ребёнка из каталога: файл или пустой каталог */
int ramfs_remove_child(vfs_node_t *parent, const char *name) {
    if (!parent || !name || (parent->type & VFS_DIRECTORY) == 0) {
        return -1;
    }

    ramfs_node_t *ramfs = (ramfs_node_t *)parent->impl;
    if (!ramfs) {
        return -1;
    }

    for (size_t i = 0; i < ramfs->num_children; i++) {
        vfs_node_t *child = (vfs_node_t *)ramfs->children[i];
        if (strcmp(child->name, name) != 0) {
            continue;
        }

        ramfs_node_t *child_ramfs = (ramfs_node_t *)child->impl;
        if (child_ramfs) {
            if (child_ramfs->num_children > 0) {
                return -1; /* каталог не пуст */
            }
            if (child_ramfs->data) {
                kfree(child_ramfs->data);
            }
            kfree(child_ramfs);
        }
        kfree(child);

        for (size_t j = i; j + 1 < ramfs->num_children; j++) {
            ramfs->children[j] = ramfs->children[j + 1];
        }
        ramfs->num_children--;
        return 0;
    }

    return -1;
}

/* Initialize RAM filesystem */
vfs_node_t *ramfs_init(void) {
    serial_write("[RAMFS] Initializing RAM filesystem...\n");
    
    /* Create root directory */
    vfs_node_t *root = ramfs_create_node("/", VFS_DIRECTORY);
    if (!root) {
        serial_write("[RAMFS] Failed to create root directory\n");
        return NULL;
    }
    
    /* Create some test directories */
    vfs_node_t *dev = ramfs_create_node("dev", VFS_DIRECTORY);
    if (dev) {
        ramfs_add_child(root, dev);
    }
    
    vfs_node_t *tmp = ramfs_create_node("tmp", VFS_DIRECTORY);
    if (tmp) {
        ramfs_add_child(root, tmp);
    }
    
    /* /proc с живыми данными: версия, CPUID, память, uptime */
    vfs_node_t *proc = procfs_init();
    if (proc) {
        ramfs_add_child(root, proc);
    }
    
    vfs_node_t *bin = ramfs_create_node("bin", VFS_DIRECTORY);
    if (bin) {
        ramfs_add_child(root, bin);
        
        vfs_node_t *bash = ramfs_create_node("bash", VFS_FILE);
        if (bash) {
            bash->size = userspace_bash_elf_len;
            ramfs_node_t *bash_ramfs = (ramfs_node_t *)bash->impl;
            bash_ramfs->data = kmalloc(userspace_bash_elf_len);
            if (bash_ramfs->data) {
                for (unsigned int i = 0; i < userspace_bash_elf_len; i++) {
                    bash_ramfs->data[i] = userspace_bash_elf[i];
                }
            }
            ramfs_add_child(bin, bash);
        }
        
        vfs_node_t *fractal = ramfs_create_node("fractal", VFS_FILE);
        if (fractal) {
            fractal->size = userspace_fractal_elf_len;
            ramfs_node_t *fractal_ramfs = (ramfs_node_t *)fractal->impl;
            fractal_ramfs->data = kmalloc(userspace_fractal_elf_len);
            if (fractal_ramfs->data) {
                for (unsigned int i = 0; i < userspace_fractal_elf_len; i++) {
                    fractal_ramfs->data[i] = userspace_fractal_elf[i];
                }
            }
            ramfs_add_child(bin, fractal);
        }
        
        vfs_node_t *sh = ramfs_create_node("sh", VFS_SYMLINK);
        if (sh) {
            sh->ptr = bash;
            ramfs_add_child(bin, sh);
        }
    }
    
    serial_write("[RAMFS] RAM filesystem initialized with /dev, /tmp, and /bin\n");
    
    return root;
}
