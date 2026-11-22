/* Voder OS - RAM Filesystem Header */

#ifndef _RAMFS_H
#define _RAMFS_H

#include "vfs.h"

/* Initialize RAM filesystem and return root node */
vfs_node_t *ramfs_init(void);

/* Create new RAM filesystem node */
vfs_node_t *ramfs_create_node(const char *name, uint32_t type);

/* Add child to directory */
int ramfs_add_child(vfs_node_t *parent, vfs_node_t *child);

/* Remove child from directory (only files or empty directories) */
int ramfs_remove_child(vfs_node_t *parent, const char *name);

#endif /* _RAMFS_H */
