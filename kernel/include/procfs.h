/* Voder OS - procfs: динамические файлы /proc */

#ifndef _PROCFS_H
#define _PROCFS_H

#include "vfs.h"

/* Создаёт каталог /proc с живыми файлами (version, cpuinfo, meminfo, uptime) */
vfs_node_t *procfs_init(void);

#endif /* _PROCFS_H */
