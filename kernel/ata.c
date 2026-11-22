#include "include/ata.h"
#include <stddef.h>

extern void serial_write(const char *str);

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint16_t inw(uint16_t port) {
    uint16_t ret;
    __asm__ volatile("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outw(uint16_t port, uint16_t val) {
    __asm__ volatile("outw %0, %1" : : "a"(val), "Nd"(port));
}

/* Delay for ATA PIO */
static void ata_delay(void) {
    inb(ATA_PRIMARY_CTRL);
    inb(ATA_PRIMARY_CTRL);
    inb(ATA_PRIMARY_CTRL);
    inb(ATA_PRIMARY_CTRL);
}

void ata_init(void) {
    serial_write("[ATA] Initializing ATA PIO...\r\n");
    // We will assume the disk is at Primary Master for now.
}

static bool ata_wait_bsy(void) {
    int timeout = 100000;
    while ((inb(ATA_PRIMARY_IO + 7) & 0x80) && --timeout);
    return timeout > 0;
}

static bool ata_wait_rdy(void) {
    int timeout = 100000;
    while (!(inb(ATA_PRIMARY_IO + 7) & 0x40) && --timeout);
    return timeout > 0;
}

static bool ata_wait_drq(void) {
    int timeout = 100000;
    while (!(inb(ATA_PRIMARY_IO + 7) & 0x08) && --timeout);
    return timeout > 0;
}

bool ata_read_sectors(uint32_t lba, uint8_t sector_count, uint8_t *buffer) {
    extern void serial_write(const char *str);
    serial_write("[ATA] ata_read_sectors started\r\n");
    if (!ata_wait_bsy()) {
        serial_write("[ATA] ata_wait_bsy timeout\r\n");
        return false;
    }
    serial_write("[ATA] ata_wait_bsy passed\r\n");
    
    outb(ATA_PRIMARY_IO + 6, 0xE0 | ((lba >> 24) & 0x0F));
    outb(ATA_PRIMARY_IO + 2, sector_count);
    outb(ATA_PRIMARY_IO + 3, (uint8_t) lba);
    outb(ATA_PRIMARY_IO + 4, (uint8_t)(lba >> 8));
    outb(ATA_PRIMARY_IO + 5, (uint8_t)(lba >> 16));
    
    outb(ATA_PRIMARY_IO + 7, 0x20); // Read with retry
    serial_write("[ATA] Command sent\r\n");
    
    uint16_t *buf16 = (uint16_t *)buffer;
    
    for (int i = 0; i < sector_count; i++) {
        if (!ata_wait_bsy()) return false;
        if (!ata_wait_drq()) return false;
        for (int j = 0; j < 256; j++) {
            buf16[i * 256 + j] = inw(ATA_PRIMARY_IO + 0);
        }
    }
    
    return true;
}

bool ata_write_sectors(uint32_t lba, uint8_t sector_count, const uint8_t *buffer) {
    ata_wait_bsy();
    
    outb(ATA_PRIMARY_IO + 6, 0xE0 | ((lba >> 24) & 0x0F));
    outb(ATA_PRIMARY_IO + 2, sector_count);
    outb(ATA_PRIMARY_IO + 3, (uint8_t) lba);
    outb(ATA_PRIMARY_IO + 4, (uint8_t)(lba >> 8));
    outb(ATA_PRIMARY_IO + 5, (uint8_t)(lba >> 16));
    
    outb(ATA_PRIMARY_IO + 7, 0x30); // Write with retry
    
    const uint16_t *buf16 = (const uint16_t *)buffer;
    
    for (int i = 0; i < sector_count; i++) {
        ata_wait_bsy();
        ata_wait_rdy();
        for (int j = 0; j < 256; j++) {
            outw(ATA_PRIMARY_IO + 0, buf16[i * 256 + j]);
        }
        outb(ATA_PRIMARY_IO + 7, 0xE7); // Cache flush
    }
    
    return true;
}
