#include "include/fat32.h"
#include "include/ata.h"
#include <stddef.h>

extern void serial_write(const char *str);
extern void *kmalloc(size_t size);
extern void kfree(void *ptr);

// Helper for strings
static int memcmp(const void *s1, const void *s2, size_t n) {
    const unsigned char *p1 = s1, *p2 = s2;
    while(n--) {
        if(*p1 != *p2) return *p1 - *p2;
        p1++; p2++;
    }
    return 0;
}

static void memcpy(void *dest, const void *src, size_t n) {
    unsigned char *d = dest;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
}

static size_t strlen(const char *str) {
    size_t len = 0;
    while(str[len]) len++;
    return len;
}

typedef struct {
    uint32_t partition_lba;
    uint32_t bytes_per_sector;
    uint32_t sectors_per_cluster;
    uint32_t reserved_sectors;
    uint32_t num_fats;
    uint32_t fat_size;
    uint32_t root_cluster;
    uint32_t fat_lba;
    uint32_t data_lba;
} fat32_info_t;

static fat32_info_t fat_info;

static uint32_t fat32_get_cluster_lba(uint32_t cluster) {
    return fat_info.data_lba + (cluster - 2) * fat_info.sectors_per_cluster;
}

static uint32_t fat32_get_next_cluster(uint32_t cluster) {
    uint32_t fat_offset = cluster * 4;
    uint32_t fat_sector = fat_info.fat_lba + (fat_offset / 512);
    uint32_t ent_offset = fat_offset % 512;
    
    uint8_t sector[512];
    ata_read_sectors(fat_sector, 1, sector);
    
    uint32_t next = *(uint32_t*)&sector[ent_offset] & 0x0FFFFFFF;
    return next;
}

// Minimal implementation: read entire file into buffer (max 1MB or so)
static int64_t fat32_read_impl(vfs_node_t *node, uint64_t offset, uint64_t size, uint8_t *buffer) {
    if (offset >= node->size) return 0;
    if (offset + size > node->size) size = node->size - offset;
    
    uint32_t cluster = node->impl;
    uint32_t cluster_size = fat_info.sectors_per_cluster * 512;
    
    // Skip to correct cluster based on offset
    uint32_t cluster_skip = offset / cluster_size;
    for (uint32_t i = 0; i < cluster_skip; i++) {
        cluster = fat32_get_next_cluster(cluster);
        if (cluster >= 0x0FFFFFF8) return 0; // EOF
    }
    
    uint32_t current_offset = offset % cluster_size;
    uint32_t bytes_read = 0;
    
    uint8_t *cluster_buf = kmalloc(cluster_size);
    if (!cluster_buf) return -1;
    
    while (bytes_read < size && cluster < 0x0FFFFFF8) {
        uint32_t lba = fat32_get_cluster_lba(cluster);
        ata_read_sectors(lba, fat_info.sectors_per_cluster, cluster_buf);
        
        uint32_t to_copy = cluster_size - current_offset;
        if (to_copy > size - bytes_read) to_copy = size - bytes_read;
        
        memcpy(buffer + bytes_read, cluster_buf + current_offset, to_copy);
        bytes_read += to_copy;
        current_offset = 0;
        
        cluster = fat32_get_next_cluster(cluster);
    }
    
    kfree(cluster_buf);
    return bytes_read;
}

static vfs_node_t *fat32_finddir_impl(vfs_node_t *node, const char *name) {
    uint32_t cluster = node->impl;
    uint32_t cluster_size = fat_info.sectors_per_cluster * 512;
    uint8_t *cluster_buf = kmalloc(cluster_size);
    if (!cluster_buf) return NULL;
    
    // Convert name to 8.3 FAT format
    char fat_name[11];
    for (int i = 0; i < 11; i++) fat_name[i] = ' ';
    
    int name_idx = 0;
    int fat_idx = 0;
    while (name[name_idx] && name[name_idx] != '.' && fat_idx < 8) {
        char c = name[name_idx++];
        if (c >= 'a' && c <= 'z') c -= 32;
        fat_name[fat_idx++] = c;
    }
    
    if (name[name_idx] == '.') {
        name_idx++;
        fat_idx = 8;
        while (name[name_idx] && fat_idx < 11) {
            char c = name[name_idx++];
            if (c >= 'a' && c <= 'z') c -= 32;
            fat_name[fat_idx++] = c;
        }
    }
    
    while (cluster < 0x0FFFFFF8) {
        uint32_t lba = fat32_get_cluster_lba(cluster);
        ata_read_sectors(lba, fat_info.sectors_per_cluster, cluster_buf);
        
        for (uint32_t offset = 0; offset < cluster_size; offset += 32) {
            uint8_t *entry = &cluster_buf[offset];
            if (entry[0] == 0x00) goto not_found; // End of directory
            if (entry[0] == 0xE5) continue; // Deleted
            if (entry[11] == 0x0F) continue; // LFN
            
            if (memcmp(entry, fat_name, 11) == 0) {
                // Found it!
                vfs_node_t *child = kmalloc(sizeof(vfs_node_t));
                for(int i=0; i<VFS_MAX_NAME; i++) child->name[i] = 0;
                for(int i=0; name[i] && i<VFS_MAX_NAME-1; i++) child->name[i] = name[i];
                
                child->type = (entry[11] & 0x10) ? VFS_DIRECTORY : VFS_FILE;
                child->size = *(uint32_t*)&entry[28];
                child->impl = ((uint32_t)entry[21] << 24) | ((uint32_t)entry[20] << 16) | ((uint32_t)entry[27] << 8) | (uint32_t)entry[26];
                
                child->read = fat32_read_impl;
                child->finddir = child->type == VFS_DIRECTORY ? fat32_finddir_impl : NULL;
                
                kfree(cluster_buf);
                return child;
            }
        }
        
        cluster = fat32_get_next_cluster(cluster);
    }
    
not_found:
    kfree(cluster_buf);
    return NULL;
}

vfs_node_t *fat32_init(void) {
    serial_write("[FAT32] Initializing...\r\n");
    
    serial_write("[FAT32] Calling kmalloc...\r\n");
    uint8_t *sector = kmalloc(512);
    
    if (!sector) {
        serial_write("[FAT32] Failed to allocate sector\r\n");
        return NULL;
    }
    
    serial_write("[FAT32] Zeroing sector buffer...\r\n");
    volatile uint8_t *vsector = (volatile uint8_t *)sector;
    for (int i = 0; i < 512; i++) vsector[i] = 0;
    
    serial_write("[FAT32] Reading LBA 0...\r\n");
    // Read MBR
    bool ok = ata_read_sectors(0, 1, sector);
    if (!ok) {
        serial_write("[FAT32] ATA read failed for LBA 0\r\n");
        return NULL;
    }
    serial_write("[FAT32] LBA 0 read OK\r\n");
    
    // Check if it's a valid MBR or BPB (0xAA55)
    if (sector[510] != 0x55 || sector[511] != 0xAA) {
        serial_write("[FAT32] Invalid MBR/BPB signature\r\n");
        return NULL;
    }
    
    // Check if it's a BPB (starts with JMP instruction)
    if (sector[0] == 0xEB || sector[0] == 0xE9) {
        fat_info.partition_lba = 0;
    } else {
        // Read Partition 1 LBA
        fat_info.partition_lba = *(uint32_t*)&sector[0x1BE + 8];
        // Read BPB
        ata_read_sectors(fat_info.partition_lba, 1, sector);
    }
    
    fat_info.bytes_per_sector = *(uint16_t*)&sector[11];
    fat_info.sectors_per_cluster = sector[13];
    fat_info.reserved_sectors = *(uint16_t*)&sector[14];
    fat_info.num_fats = sector[16];
    fat_info.fat_size = *(uint32_t*)&sector[36];
    fat_info.root_cluster = *(uint32_t*)&sector[44];
    
    fat_info.fat_lba = fat_info.partition_lba + fat_info.reserved_sectors;
    fat_info.data_lba = fat_info.fat_lba + (fat_info.num_fats * fat_info.fat_size);
    
    vfs_node_t *root = kmalloc(sizeof(vfs_node_t));
    for(int i=0; i<VFS_MAX_NAME; i++) root->name[i] = 0;
    root->name[0] = '/';
    
    root->type = VFS_DIRECTORY;
    root->impl = fat_info.root_cluster;
    root->finddir = fat32_finddir_impl;
    
    serial_write("[FAT32] Initialization complete\r\n");
    return root;
}
