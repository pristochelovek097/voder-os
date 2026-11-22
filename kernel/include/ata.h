#ifndef _ATA_H
#define _ATA_H

#include <stdint.h>
#include <stdbool.h>

#define ATA_PRIMARY_IO      0x1F0
#define ATA_PRIMARY_CTRL    0x3F6

void ata_init(void);
bool ata_read_sectors(uint32_t lba, uint8_t sector_count, uint8_t *buffer);
bool ata_write_sectors(uint32_t lba, uint8_t sector_count, const uint8_t *buffer);

#endif /* _ATA_H */
