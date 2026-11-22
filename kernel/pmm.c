/* Voder OS - Physical Memory Manager (bitmap allocator)
 *
 * The bitmap is placed inside the first usable region reported by the
 * bootloader and covers every physical page up to the highest usable address.
 * All non-usable regions (reserved, ACPI, kernel, framebuffer, bootloader) are
 * pre-marked as used, so this works with any amount of RAM instead of the old
 * hardcoded 16MB..272MB window.
 */

#include "include/pmm.h"
#include "include/limine.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define PAGE_SIZE 4096

/* External functions */
extern void serial_write(const char *str);

/* Limine memory map request */
__attribute__((used, section(".requests")))
static volatile struct limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST,
    .revision = 0
};

static uint64_t *bitmap = NULL;
static uint64_t bitmap_size = 0;      /* in uint64_t entries */
static uint64_t total_pages = 0;      /* managed (usable) pages */
static uint64_t used_pages = 0;       /* currently allocated pages */
static uint64_t max_page_index = 0;   /* highest page covered by the bitmap */
static uint64_t bitmap_phys = 0;
static uint64_t bitmap_pages = 0;
static uint64_t hhdm_offset = 0xFFFF800000000000ULL;

static volatile int pmm_lock = 0;

static void serial_hex64(const char *label, uint64_t value) {
    static const char hexd[] = "0123456789ABCDEF";
    char buf[19];
    serial_write(label);
    serial_write("0x");
    for (int i = 0; i < 16; i++) {
        buf[i] = hexd[(value >> (60 - i * 4)) & 0xF];
    }
    buf[16] = '\0';
    serial_write(buf);
    serial_write("\r\n");
}

static void serial_dec64(uint64_t n) {
    char buf[21];
    int pos = 0;
    if (n == 0) {
        serial_write("0");
        return;
    }
    while (n > 0) {
        buf[pos++] = (char)('0' + (n % 10));
        n /= 10;
    }
    buf[pos] = '\0';
    for (int i = 0; i < pos / 2; i++) {
        char t = buf[i];
        buf[i] = buf[pos - 1 - i];
        buf[pos - 1 - i] = t;
    }
    serial_write(buf);
}

static inline void bitmap_set(uint64_t index) {
    bitmap[index / 64] |= (1ULL << (index % 64));
}

static inline void bitmap_clear(uint64_t index) {
    bitmap[index / 64] &= ~(1ULL << (index % 64));
}

static inline bool bitmap_test(uint64_t index) {
    return (bitmap[index / 64] & (1ULL << (index % 64))) != 0;
}

static void lock_pmm(void) {
    while (__sync_lock_test_and_set(&pmm_lock, 1)) {
        __asm__ volatile("pause");
    }
}

static void unlock_pmm(void) {
    __sync_lock_release(&pmm_lock);
}

static void reserve_range(uint64_t base, uint64_t length) {
    if (length == 0) return;
    uint64_t start = base / PAGE_SIZE;
    uint64_t end = (base + length + PAGE_SIZE - 1) / PAGE_SIZE;
    if (end > max_page_index) end = max_page_index;
    for (uint64_t p = start; p < end; p++) {
        if (!bitmap_test(p)) {
            bitmap_set(p);
            used_pages++;
        }
    }
}

static void release_usable_range(uint64_t base, uint64_t length) {
    if (length == 0) return;
    uint64_t start = (base + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t end = (base + length) / PAGE_SIZE;
    if (end > max_page_index) end = max_page_index;
    for (uint64_t p = start; p < end; p++) {
        bitmap_clear(p);
    }
}

static void pmm_use_fallback(void) {
    /* Last-resort layout for the unlikely case that Limine did not provide a
       memory map. Only memory known to be safe on ancient PCs. */
    uint64_t base = 0x1000000;
    uint64_t size = 0x10000000;
    max_page_index = (base + size) / PAGE_SIZE;
    bitmap_size = (max_page_index + 63) / 64;
    bitmap_phys = base;
    bitmap = (uint64_t *)(bitmap_phys + hhdm_offset);
    bitmap_pages = (bitmap_size * sizeof(uint64_t) + PAGE_SIZE - 1) / PAGE_SIZE;

    for (uint64_t i = 0; i < bitmap_size; i++) bitmap[i] = ~0ULL;
    release_usable_range(base, size);
    reserve_range(0, 0x100000);
    reserve_range(bitmap_phys, bitmap_pages * PAGE_SIZE);
    total_pages = size / PAGE_SIZE;
    serial_write("[PMM] WARNING: no memory map, using fallback window\r\n");
}

void pmm_init(uint64_t hhdm) {
    hhdm_offset = hhdm;
    serial_write("[PMM] Initializing from Limine memory map\r\n");

    if (memmap_request.response == NULL ||
        memmap_request.response->entry_count == 0) {
        pmm_use_fallback();
        return;
    }

    struct limine_memmap_response *resp = memmap_request.response;
    struct limine_memmap_entry **entries = resp->entries;

    /* Find the highest usable physical address. */
    uint64_t highest = 0;
    for (uint64_t i = 0; i < resp->entry_count; i++) {
        struct limine_memmap_entry *e = entries[i];
        if (e->type == LIMINE_MEMMAP_USABLE) {
            uint64_t end = e->base + e->length;
            if (end > highest) highest = end;
        }
    }
    if (highest < 0x1000000) highest = 0x1000000;

    max_page_index = highest / PAGE_SIZE;
    bitmap_size = (max_page_index + 63) / 64;
    uint64_t bitmap_bytes = bitmap_size * sizeof(uint64_t);
    bitmap_pages = (bitmap_bytes + PAGE_SIZE - 1) / PAGE_SIZE;

    /* Place the bitmap in the first usable region that is large enough and
       does not sit in the first megabyte. */
    bitmap_phys = 0;
    for (uint64_t i = 0; i < resp->entry_count; i++) {
        struct limine_memmap_entry *e = entries[i];
        if (e->type != LIMINE_MEMMAP_USABLE) continue;
        uint64_t base = (e->base + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        if (base < 0x100000) base = 0x100000;
        if (base + bitmap_bytes > e->base + e->length) continue;
        bitmap_phys = base;
        break;
    }

    if (bitmap_phys == 0) {
        serial_write("[PMM] ERROR: no room for page bitmap\r\n");
        for (;;) __asm__ volatile("cli; hlt");
    }

    bitmap = (uint64_t *)(bitmap_phys + hhdm_offset);

    /* Everything starts as used; only usable regions are released. */
    for (uint64_t i = 0; i < bitmap_size; i++) bitmap[i] = ~0ULL;
    used_pages = 0;
    total_pages = 0;

    for (uint64_t i = 0; i < resp->entry_count; i++) {
        struct limine_memmap_entry *e = entries[i];
        if (e->type != LIMINE_MEMMAP_USABLE) continue;

        release_usable_range(e->base, e->length);

        uint64_t start = (e->base + PAGE_SIZE - 1) / PAGE_SIZE;
        uint64_t end = (e->base + e->length) / PAGE_SIZE;
        if (end > max_page_index) end = max_page_index;
        if (end > start) total_pages += end - start;
    }

    /* Never hand out the first megabyte (real-mode/BIOS structures). */
    reserve_range(0, 0x100000);
    /* The bitmap itself. */
    reserve_range(bitmap_phys, bitmap_pages * PAGE_SIZE);

    serial_write("[PMM] Usable memory: ");
    serial_dec64(total_pages * PAGE_SIZE / (1024 * 1024));
    serial_write(" MiB, bitmap at ");
    serial_hex64("", bitmap_phys);
    serial_write("[PMM] Physical memory manager initialized\r\n");
}

uint64_t pmm_alloc_page(void) {
    lock_pmm();

    uint64_t found = (uint64_t)-1;
    for (uint64_t i = 0; i < bitmap_size; i++) {
        if (bitmap[i] == ~0ULL) continue;
        for (int bit = 0; bit < 64; bit++) {
            uint64_t idx = i * 64 + bit;
            if (idx >= max_page_index) break;
            if (!(bitmap[i] & (1ULL << bit))) {
                found = idx;
                break;
            }
        }
        if (found != (uint64_t)-1) break;
    }

    if (found == (uint64_t)-1) {
        unlock_pmm();
        serial_write("[PMM] ERROR: Out of memory!\r\n");
        return 0;
    }

    bitmap_set(found);
    used_pages++;
    unlock_pmm();

    return found * PAGE_SIZE;
}

void pmm_free_page(uint64_t phys) {
    uint64_t page_index = phys / PAGE_SIZE;
    if (page_index >= max_page_index) {
        serial_write("[PMM] WARNING: attempt to free invalid address\r\n");
        return;
    }

    lock_pmm();
    if (!bitmap_test(page_index)) {
        unlock_pmm();
        serial_write("[PMM] WARNING: attempt to free unallocated page\r\n");
        return;
    }
    bitmap_clear(page_index);
    if (used_pages > 0) used_pages--;
    unlock_pmm();
}

uint64_t pmm_get_total_memory(void) {
    return total_pages * PAGE_SIZE;
}

uint64_t pmm_get_used_memory(void) {
    return used_pages * PAGE_SIZE;
}

uint64_t pmm_get_free_memory(void) {
    return (total_pages > used_pages) ? (total_pages - used_pages) * PAGE_SIZE : 0;
}
