#ifndef _FAT32_H
#define _FAT32_H

#include "vfs.h"
#include <stdint.h>

/* Initialize FAT32 filesystem and mount it on the given path */
vfs_node_t *fat32_init(void);

#endif /* _FAT32_H */
