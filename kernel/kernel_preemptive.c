/* Voder OS - Preemptive Scheduler with Timer Interrupts */

#include "include/limine.h"
#include "include/syscall.h"
#include "include/vfs.h"
#include "include/ramfs.h"
#include "include/elf.h"
#include "include/gdt.h"
#include "include/pmm.h"
#include "include/pagetable.h"
#include "include/process.h"
#include "include/cpu.h"
#include "include/smp.h"
#include "init_elf.h"
#include "font8x16.h"
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

extern unsigned char userspace_init_elf[];
extern unsigned int userspace_init_elf_len;

/* Limine requests */
__attribute__((used, section(".requests_start_marker")))
static volatile LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".requests")))
static volatile LIMINE_BASE_REVISION(2);

__attribute__((used, section(".requests")))
static volatile struct limine_hhdm_request hhdm_request = {
    .id = LIMINE_HHDM_REQUEST,
    .revision = 0
};

__attribute__((used, section(".requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST,
    .revision = 0
};

__attribute__((used, section(".requests_end_marker")))
static volatile LIMINE_REQUESTS_END_MARKER;

/* Port I/O */
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

/* Serial */
static bool serial_present = false;
static volatile int serial_lock = 0;

static void serial_lock_take(void) {
    while (__sync_lock_test_and_set(&serial_lock, 1)) {
        __asm__ volatile("pause");
    }
}

static void serial_lock_release(void) {
    __sync_lock_release(&serial_lock);
}

static void serial_init(void) {
    /* If no UART is decoded at 0x3F8, the LSR reads 0xFF on most chipsets.
       Writing to a missing UART is harmless, but waiting for THR-empty on it
       would hang forever, so remember whether it looks real. */
    serial_present = (inb(0x3F8 + 5) != 0xFF);

    outb(0x3F8 + 1, 0x00);
    outb(0x3F8 + 3, 0x80);
    outb(0x3F8 + 0, 0x03);
    outb(0x3F8 + 1, 0x00);
    outb(0x3F8 + 3, 0x03);
    outb(0x3F8 + 2, 0xC7);
    outb(0x3F8 + 4, 0x0B);
}

bool serial_is_present(void) {
    return serial_present;
}

static void serial_putc_unlocked(char c) {
    if (!serial_present) return;
    /* Bounded wait: a broken/missing UART must never hang the kernel. */
    for (int i = 0; i < 100000; i++) {
        if (inb(0x3F8 + 5) & 0x20) {
            outb(0x3F8, (uint8_t)c);
            return;
        }
    }
}

void serial_putc(char c) {
    serial_lock_take();
    serial_putc_unlocked(c);
    serial_lock_release();
}

void serial_write(const char *str) {
    if (!serial_present) return;
    serial_lock_take();
    while (*str) {
        serial_putc_unlocked(*str++);
    }
    serial_lock_release();
}



/* Framebuffer */
static struct limine_framebuffer *framebuffer;
static int fb_row = 0;
static int fb_col = 0;
static uint16_t fb_bpp = 32;

/* Early console fallback: VGA text buffer through HHDM. Used before the
   framebuffer is up, or when Limine provides no usable graphics mode. */
static uint64_t boot_hhdm = 0xFFFF800000000000ULL;
static uint16_t *vga_buf = NULL;
static int vga_row = 0;
static int vga_col = 0;

static void vga_init(void) {
    vga_buf = (uint16_t *)(boot_hhdm + 0xB8000ULL);
    for (int i = 0; i < 80 * 25; i++) {
        vga_buf[i] = (uint16_t)(0x07 << 8) | ' ';
    }
    vga_row = 0;
    vga_col = 0;
}

static void vga_scroll(void) {
    for (int row = 0; row < 24; row++) {
        for (int col = 0; col < 80; col++) {
            vga_buf[row * 80 + col] = vga_buf[(row + 1) * 80 + col];
        }
    }
    for (int col = 0; col < 80; col++) {
        vga_buf[24 * 80 + col] = (uint16_t)(0x07 << 8) | ' ';
    }
    vga_row = 24;
}

static void vga_putc(char c, uint8_t vga_color) {
    if (!vga_buf) return;

    if (c == '\n') {
        vga_col = 0;
        if (++vga_row >= 25) vga_scroll();
        return;
    }
    if (c == '\r') {
        vga_col = 0;
        return;
    }
    if (c == '\b') {
        if (vga_col > 0) vga_col--;
        vga_buf[vga_row * 80 + vga_col] = (uint16_t)(vga_color << 8) | ' ';
        return;
    }

    vga_buf[vga_row * 80 + vga_col] =
        (uint16_t)(((uint16_t)vga_color << 8) | (unsigned char)c);
    if (++vga_col >= 80) {
        vga_col = 0;
        if (++vga_row >= 25) vga_scroll();
    }
}

static void vga_print(const char *s, uint8_t color) {
    while (*s) vga_putc(*s++, color);
}

static void fb_print(const char *str, uint8_t color);

/* Early diagnostics go to both consoles: the framebuffer may be in a
   graphics mode that a particular BIOS/monitor does not actually show. */
static void boot_print(const char *s, uint8_t color) {
    fb_print(s, color);
    vga_print(s, color);
}
/* Состояние декодера UTF-8 для консоли */
static uint32_t utf8_codepoint = 0;
static int utf8_pending = 0;
static const int CHAR_WIDTH = 8;
static const int CHAR_HEIGHT = 16;

static uint32_t color_from_vga(uint8_t vga_color);
static void fb_scroll(void);

/* Pack RRGGBB into the framebuffer's native pixel format. */
static uint32_t fb_pack_color(uint32_t color) {
    if (!framebuffer) return 0;

    uint32_t r = (color >> 16) & 0xFF;
    uint32_t g = (color >> 8) & 0xFF;
    uint32_t b = color & 0xFF;

    uint8_t rs = framebuffer->red_mask_size;
    uint8_t gs = framebuffer->green_mask_size;
    uint8_t bs = framebuffer->blue_mask_size;

    if (fb_bpp == 16) {
        if (rs == 0 || gs == 0 || bs == 0) {
            rs = 5; gs = 6; bs = 5;
        }
        return ((r >> (8 - rs)) << framebuffer->red_mask_shift) |
               ((g >> (8 - gs)) << framebuffer->green_mask_shift) |
               ((b >> (8 - bs)) << framebuffer->blue_mask_shift);
    }

    if (framebuffer->red_mask_shift == 0) {
        /* BGRX byte order */
        return b | (g << 8) | (r << 16);
    }
    return color; /* RGBX */
}

static uint32_t fb_load_pixel(int x, int y) {
    uint8_t *p = (uint8_t *)framebuffer->address +
                 (uint64_t)y * framebuffer->pitch + (uint64_t)x * (fb_bpp / 8);
    if (fb_bpp == 32) return *(uint32_t *)p;
    if (fb_bpp == 16) return *(uint16_t *)p;
    if (fb_bpp == 24) return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
    return 0;
}

static void fb_store_pixel(int x, int y, uint32_t value) {
    uint8_t *p = (uint8_t *)framebuffer->address +
                 (uint64_t)y * framebuffer->pitch + (uint64_t)x * (fb_bpp / 8);
    if (fb_bpp == 32) {
        *(uint32_t *)p = value;
    } else if (fb_bpp == 16) {
        *(uint16_t *)p = (uint16_t)value;
    } else if (fb_bpp == 24) {
        p[0] = value & 0xFF;
        p[1] = (value >> 8) & 0xFF;
        p[2] = (value >> 16) & 0xFF;
    }
}

static void fb_putpixel(int x, int y, uint32_t color) {
    if (!framebuffer || x < 0 || y < 0 ||
        x >= (int)framebuffer->width || y >= (int)framebuffer->height) {
        return;
    }
    fb_store_pixel(x, y, fb_pack_color(color));
}

static void fb_draw_char(uint16_t glyph_index, int x, int y, uint32_t color) {
    /* Render character using 8x16 bitmap font */
    const uint8_t *glyph = font8x16[glyph_index % FONT_GLYPHS];

    for (int dy = 0; dy < CHAR_HEIGHT; dy++) {
        uint8_t row = glyph[dy];
        for (int dx = 0; dx < CHAR_WIDTH; dx++) {
            if (row & (0x80 >> dx)) {
                fb_putpixel(x + dx, y + dy, color);
            }
        }
    }
}

/* Unicode -> индекс глифа в font8x16 (раскладка описана в tools/genfont.py) */
static uint16_t unicode_to_glyph(uint32_t cp) {
    if (cp < 0x80) {
        return (uint16_t)cp;
    }
    if (cp >= 0x0410 && cp <= 0x044F) {      /* А..я */
        return (uint16_t)(128 + (cp - 0x0410));
    }
    if (cp == 0x0401) return 192;            /* Ё */
    if (cp == 0x0451) return 193;            /* ё */
    if (cp == 0x00A0) return (uint16_t)' ';
    if (cp == 0x2014 || cp == 0x2013) return (uint16_t)'-';
    if (cp == 0x00AB || cp == 0x00BB) return (uint16_t)'"';
    return (uint16_t)'?';
}

/* Отрисовка одного глифа с переносом строки */
static void fb_emit_glyph(uint16_t glyph, uint8_t vga_color) {
    if (!framebuffer) return;

    int max_cols = framebuffer->width / CHAR_WIDTH;
    int max_rows = framebuffer->height / CHAR_HEIGHT;
    uint32_t color = color_from_vga(vga_color);

    fb_draw_char(glyph, fb_col * CHAR_WIDTH, fb_row * CHAR_HEIGHT, color);

    fb_col++;
    if (fb_col >= max_cols) {
        fb_col = 0;
        fb_row++;
        if (fb_row >= max_rows) {
            fb_scroll();
        }
    }
}

static void fb_init(void) {
    if (framebuffer_request.response == NULL ||
        framebuffer_request.response->framebuffer_count < 1) {
        serial_write("[FB] No framebuffer, falling back to serial console\r\n");
        return;
    }
    
    framebuffer = framebuffer_request.response->framebuffers[0];

    /* The console supports 16/24/32 bpp; anything else is too unusual, so
       keep the serial console instead of writing garbage. */
    if (framebuffer->bpp != 16 && framebuffer->bpp != 24 && framebuffer->bpp != 32) {
        serial_write("[FB] Unsupported pixel format, using serial console\r\n");
        framebuffer = NULL;
        return;
    }
    fb_bpp = framebuffer->bpp;
    
    /* Clear screen to black */
    uint32_t black = fb_pack_color(0x000000);
    for (uint64_t y = 0; y < framebuffer->height; y++) {
        for (uint64_t x = 0; x < framebuffer->width; x++) {
            fb_store_pixel((int)x, (int)y, black);
        }
    }
    
    fb_row = 0;
    fb_col = 0;
}

static uint32_t color_from_vga(uint8_t vga_color) {
    /* Convert VGA color to RGB */
    static const uint32_t vga_palette[16] = {
        0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
        0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
        0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
        0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
    };
    return vga_palette[vga_color & 0x0F];
}

static void fb_scroll(void) {
    if (!framebuffer) return;
    
    /* Scroll framebuffer up by CHAR_HEIGHT pixels */
    for (uint32_t y = 0; y < framebuffer->height - CHAR_HEIGHT; y++) {
        for (uint32_t x = 0; x < framebuffer->width; x++) {
            fb_store_pixel(x, y, fb_load_pixel(x, y + CHAR_HEIGHT));
        }
    }
    
    /* Clear last line */
    uint32_t black = fb_pack_color(0x000000);
    for (uint32_t y = framebuffer->height - CHAR_HEIGHT; y < framebuffer->height; y++) {
        for (uint32_t x = 0; x < framebuffer->width; x++) {
            fb_store_pixel(x, y, black);
        }
    }
    
    fb_row = (framebuffer->height / CHAR_HEIGHT) - 1;
}

void fb_draw_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    if (!framebuffer) return;
    
    uint32_t value = fb_pack_color(color);
    for (uint32_t row = y; row < y + h && row < framebuffer->height; row++) {
        for (uint32_t col = x; col < x + w && col < framebuffer->width; col++) {
            fb_store_pixel(col, row, value);
        }
    }
}

void fb_clear_screen(void) {
    if (!framebuffer) {
        vga_init();
        return;
    }

    uint32_t black = fb_pack_color(0x000000);
    for (uint64_t y = 0; y < framebuffer->height; y++) {
        for (uint64_t x = 0; x < framebuffer->width; x++) {
            fb_store_pixel(x, y, black);
        }
    }
    fb_row = 0;
    fb_col = 0;
    utf8_pending = 0;
}

void fb_putchar(char c, uint8_t vga_color) {
    if (!framebuffer) {
        vga_putc(c, vga_color);
        return;
    }

    unsigned char byte = (unsigned char)c;

    /* Сборка UTF-8 последовательности: кириллица в шрифте занимает свои глифы. */
    if (utf8_pending > 0) {
        if ((byte & 0xC0) == 0x80) {
            utf8_codepoint = (utf8_codepoint << 6) | (byte & 0x3F);
            if (--utf8_pending == 0) {
                fb_emit_glyph(unicode_to_glyph(utf8_codepoint), vga_color);
            }
            return;
        }
        utf8_pending = 0; /* битая последовательность — рисуем байт как есть */
    }

    if (byte >= 0xF0) {
        utf8_codepoint = byte & 0x07;
        utf8_pending = 3;
        return;
    }
    if (byte >= 0xE0) {
        utf8_codepoint = byte & 0x0F;
        utf8_pending = 2;
        return;
    }
    if (byte >= 0xC0) {
        utf8_codepoint = byte & 0x1F;
        utf8_pending = 1;
        return;
    }

    int max_rows = framebuffer->height / CHAR_HEIGHT;

    if (c == '\n') {
        fb_col = 0;
        fb_row++;
        if (fb_row >= max_rows) {
            fb_scroll();
        }
        return;
    }

    if (c == '\b') {
        if (fb_col > 0) {
            fb_col--;
            /* Стираем клетку целиком: у пробела нет пикселей, поэтому рисовать
               пробел бесполезно — старый символ остался бы на экране. */
            fb_draw_rect(fb_col * CHAR_WIDTH, fb_row * CHAR_HEIGHT,
                         CHAR_WIDTH, CHAR_HEIGHT, 0x000000);
        }
        return;
    }

    fb_emit_glyph((uint16_t)byte, vga_color);
}

static void fb_print(const char *str, uint8_t color) {
    while (*str) {
        fb_putchar(*str++, color);
    }
}

/* IDT structures */
struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t type_attr;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t zero;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static struct idt_entry idt[256] __attribute__((aligned(16)));
static struct idt_ptr idtr __attribute__((aligned(16)));

void idt_load_shared(void) {
    __asm__ volatile("lidt %0" : : "m"(idtr));
}

/* External interrupt handlers from assembly */
extern void irq0_handler(void);
extern void syscall_handler(void);
extern void apic_timer_stub(void);
extern void apic_spurious_stub(void);
extern void smp_ipi_stub(void);

/* Test process structure (for simple scheduler testing) */
typedef struct {
    uint32_t id;
    char name[16];
    uint32_t counter;
    bool active;
} test_process_t;

static test_process_t processes[3];
volatile int current_process_idx = 0;
volatile uint64_t timer_ticks = 0;

extern process_t process_pool[MAX_PROCESSES];
extern bool process_used[MAX_PROCESSES];
extern process_t *current_process;
extern void tss_set_kernel_stack(uint64_t stack);

/* Timer interrupt handler - called from assembly */
uint64_t timer_interrupt_handler(uint64_t rsp) {
    /* PIC IRQs are owned by the BSP; an AP that gets one must not touch the
       global scheduler state. */
    if (smp_current_cpu_id() != bsp_cpu_id) {
        outb(0x20, 0x20);
        return rsp;
    }

    timer_ticks++;
    
    /* Send EOI to PIC */
    outb(0x20, 0x20);
    
    if (!current_process) {
        return rsp;
    }
    
    /* Only switch every 10 ticks for time slice */
    if (timer_ticks % 10 != 0) {
        return rsp;
    }
    
    /* Save current process stack */
    current_process->kernel_stack = rsp;
    
    /* Release terminated zombies (their 2MB user stack, tables and kernel
       stack leaked before, eating RAM after every spawn) */
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (process_used[i] && process_pool[i].state == PROCESS_TERMINATED &&
            &process_pool[i] != current_process) {
            process_release(process_pool[i].pid);
        }
    }
    
    /* Find next ready process (Round Robin) */
    int start_idx = current_process - process_pool;
    int next_idx = start_idx;
    for(int i = 0; i < MAX_PROCESSES; i++) {
        next_idx = (next_idx + 1) % MAX_PROCESSES;
        if (process_used[next_idx] && (process_pool[next_idx].state == PROCESS_READY || process_pool[next_idx].state == PROCESS_RUNNING)) {
            break;
        }
    }
    
    current_process = &process_pool[next_idx];
    current_process->state = PROCESS_RUNNING;
    
    /* Switch page directory if needed */
    if (current_process->regs.cr3) {
        __asm__ volatile("mov %0, %%cr3" :: "r"(current_process->regs.cr3) : "memory");
    }
    
    /* Update TSS ring 0 stack for the new process so interrupts land safely */
    tss_set_kernel_stack(current_process->kernel_stack_base);
    
    return current_process->kernel_stack;
}

/* Keyboard buffer */
#define KBD_BUF_SIZE 256
static char kbd_buffer[KBD_BUF_SIZE];
static volatile int kbd_head = 0;
static volatile int kbd_tail = 0;

static const char scancode_to_ascii[128] = {
    0, 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0, ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '-',
    0, 0, 0, '+', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

void keyboard_interrupt_handler(void) {
    if (smp_current_cpu_id() != bsp_cpu_id) {
        outb(0x20, 0x20);
        return;
    }
    uint8_t scancode = inb(0x60);
    if (!(scancode & 0x80)) { // Key press
        if (scancode < sizeof(scancode_to_ascii)) {
            char c = scancode_to_ascii[scancode];
            if (c) {
                int next = (kbd_tail + 1) % KBD_BUF_SIZE;
                if (next != kbd_head) {
                    kbd_buffer[kbd_tail] = c;
                    kbd_tail = next;
                }
            }
        }
    }
    outb(0x20, 0x20); // EOI
}

int keyboard_getc(void) {
    /* Poll serial port (COM1) for input */
    uint8_t lsr = inb(0x3F8 + 5);
    if (lsr != 0xFF && (lsr & 1)) {
        char c = inb(0x3F8);
        /* Convert carriage return from serial terminal to newline */
        if (c == '\r') c = '\n';
        /* Convert DEL (127) to backspace (8) */
        if (c == 127) c = '\b';
        return c;
    }
    
    if (kbd_head == kbd_tail) return -1;
    char c = kbd_buffer[kbd_head];
    kbd_head = (kbd_head + 1) % KBD_BUF_SIZE;
    return c;
}

/* IDT functions */
static void idt_set_gate(uint8_t num, uint64_t handler) {
    idt[num].offset_low = handler & 0xFFFF;
    idt[num].selector = 0x08; /* Kernel code segment */
    idt[num].ist = 0;
    idt[num].type_attr = 0x8E; /* Present, DPL=0, Interrupt Gate */
    idt[num].offset_mid = (handler >> 16) & 0xFFFF;
    idt[num].offset_high = (handler >> 32) & 0xFFFFFFFF;
    idt[num].zero = 0;
}

static void idt_set_user_gate(uint8_t num, uint64_t handler) {
    idt[num].offset_low = handler & 0xFFFF;
    idt[num].selector = 0x08; /* Kernel code segment */
    idt[num].ist = 0;
    idt[num].type_attr = 0xEF; /* Present, DPL=3, Trap Gate (keeps IF=1) */
    idt[num].offset_mid = (handler >> 16) & 0xFFFF;
    idt[num].offset_high = (handler >> 32) & 0xFFFFFFFF;
    idt[num].zero = 0;
}

struct registers {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t int_num, err_code;
    uint64_t rip, cs, rflags, rsp, ss;
};

void kernel_panic(struct registers *regs) {
    /* If we are still in text mode (or the framebuffer never came up), paint
       the VGA buffer red so the panic is visible on a real BIOS screen. */
    if (!framebuffer) {
        if (vga_buf) {
            for (int i = 0; i < 80 * 25; i++) {
                vga_buf[i] = (uint16_t)(0x4F << 8) | ' ';
            }
            vga_row = 0;
            vga_col = 0;
            vga_print("KERNEL PANIC - early boot failure\n", 0x0F);
        }
    }
    
    /* Draw red background */
    if (framebuffer) {
        fb_draw_rect(0, 0, framebuffer->width, framebuffer->height, 0xAA0000);
    }
    
    fb_col = 2;
    fb_row = 2;
    
    const char *msg1 = "=================================================";
    const char *msg2 = "                  KERNEL PANIC                   ";
    const char *msg3 = "=================================================";
    const char *msg4 = "An unhandled exception occurred (CPU Fault).     ";
    const char *msg5 = "System halted to prevent data corruption.        ";
    const char *msg6 = "Please restart your computer.                    ";
    
    for(const char *p = msg1; *p; p++) fb_putchar(*p, 0x0F); fb_col = 2; fb_row++;
    for(const char *p = msg2; *p; p++) fb_putchar(*p, 0x0F); fb_col = 2; fb_row++;
    for(const char *p = msg3; *p; p++) fb_putchar(*p, 0x0F); fb_col = 2; fb_row++;
    fb_row++;
    for(const char *p = msg4; *p; p++) fb_putchar(*p, 0x0F); fb_col = 2; fb_row++;
    for(const char *p = msg5; *p; p++) fb_putchar(*p, 0x0F); fb_col = 2; fb_row++;
    for(const char *p = msg6; *p; p++) fb_putchar(*p, 0x0F); fb_col = 2; fb_row++;
    fb_row++;
    
    /* Print detailed info using a simple hex printer */
    char hex[] = "0123456789ABCDEF";
    
    #define PRINT_HEX(label, val) do { \
        serial_write(label); \
        for(const char *p = label; *p; p++) fb_putchar(*p, 0x0F); \
        fb_putchar('0', 0x0F); fb_putchar('x', 0x0F); \
        serial_write("0x"); \
        for(int i = 15; i >= 0; i--) { \
            char c = hex[((val) >> (i * 4)) & 0xF]; \
            fb_putchar(c, 0x0F); \
            serial_putc(c); \
        } \
        fb_col = 2; fb_row++; \
        serial_write("\n"); \
    } while(0)
    
    PRINT_HEX("EXCEPTION NUM:  ", regs->int_num);
    PRINT_HEX("ERROR CODE:     ", regs->err_code);
    PRINT_HEX("INSTRUCTION IP: ", regs->rip);
    PRINT_HEX("FLAGS:          ", regs->rflags);
    PRINT_HEX("STACK POINTER:  ", regs->rsp);
    
    uint64_t cr2;
    __asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
    if (regs->int_num == 14) {
        PRINT_HEX("PAGE FAULT ADDR:", cr2);
    }
    
    extern process_t *current_process;
    if (current_process && current_process->pid == 1) {
        fb_print("\nKERNEL PANIC: Init process died from exception!\n", 0x0C);
    }
    
    while(1) {
        __asm__ volatile("cli; hlt");
    }
}

extern void isr0(void); extern void isr1(void); extern void isr2(void); extern void isr3(void);
extern void isr4(void); extern void isr5(void); extern void isr6(void); extern void isr7(void);
extern void isr8(void); extern void isr9(void); extern void isr10(void); extern void isr11(void);
extern void isr12(void); extern void isr13(void); extern void isr14(void); extern void isr15(void);
extern void isr16(void); extern void isr17(void); extern void isr18(void); extern void isr19(void);
extern void isr20(void); extern void isr21(void); extern void isr22(void); extern void isr23(void);
extern void isr24(void); extern void isr25(void); extern void isr26(void); extern void isr27(void);
extern void isr28(void); extern void isr29(void); extern void isr30(void); extern void isr31(void);

static void idt_init(void) {
    serial_write("[IDT] Initializing IDT...\r\n");
    
    /* Clear IDT */
    for (int i = 0; i < 256; i++) {
        idt[i].offset_low = 0;
        idt[i].selector = 0;
        idt[i].ist = 0;
        idt[i].type_attr = 0;
        idt[i].offset_mid = 0;
        idt[i].offset_high = 0;
        idt[i].zero = 0;
    }
    
    uint64_t isrs[32] = {
        (uint64_t)isr0, (uint64_t)isr1, (uint64_t)isr2, (uint64_t)isr3,
        (uint64_t)isr4, (uint64_t)isr5, (uint64_t)isr6, (uint64_t)isr7,
        (uint64_t)isr8, (uint64_t)isr9, (uint64_t)isr10, (uint64_t)isr11,
        (uint64_t)isr12, (uint64_t)isr13, (uint64_t)isr14, (uint64_t)isr15,
        (uint64_t)isr16, (uint64_t)isr17, (uint64_t)isr18, (uint64_t)isr19,
        (uint64_t)isr20, (uint64_t)isr21, (uint64_t)isr22, (uint64_t)isr23,
        (uint64_t)isr24, (uint64_t)isr25, (uint64_t)isr26, (uint64_t)isr27,
        (uint64_t)isr28, (uint64_t)isr29, (uint64_t)isr30, (uint64_t)isr31
    };
    
    for (int i = 0; i < 32; i++) {
        idt_set_gate(i, isrs[i]);
    }
    
    /* Set timer interrupt handler (IRQ0 = interrupt 32) */
    idt_set_gate(32, (uint64_t)irq0_handler);
    
    /* Set keyboard interrupt handler (IRQ1 = interrupt 33) */
    extern void irq1_handler(void);
    idt_set_gate(33, (uint64_t)irq1_handler);
    
    /* Set syscall interrupt handler (int 0x80 = interrupt 128) */
    idt_set_user_gate(0x80, (uint64_t)syscall_handler);
    serial_write("[OK] System calls initialized\n");
    syscall_init();
    
    /* Local APIC timer, IPI work and spurious vectors */
    idt_set_gate(0x30, (uint64_t)apic_timer_stub);
    idt_set_gate(0x31, (uint64_t)smp_ipi_stub);
    idt_set_gate(0xFF, (uint64_t)apic_spurious_stub);
    
    /* Enable PS/2 keyboard port explicitly just in case */
    outb(0x64, 0xAE);
    
    /* Flush PS/2 keyboard buffer, but never spin forever if no controller
       answers (inb() returns 0xFF on many machines in that case). */
    for (int i = 0; i < 256 && (inb(0x64) & 1); i++) {
        inb(0x60);
    }
    
    /* Setup IDTR */
    idtr.limit = sizeof(idt) - 1;
    idtr.base = (uint64_t)&idt;
    
    /* Load IDT */
    idt_load_shared();
    
    serial_write("[IDT] IDT loaded\r\n");
}

static void pic_remap(void) {
    serial_write("[PIC] Remapping PIC...\r\n");
    
    /* Save masks */
    uint8_t mask1 = inb(0x21);
    uint8_t mask2 = inb(0xA1);
    
    /* Start initialization */
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    
    /* Set vector offsets */
    outb(0x21, 0x20); /* IRQ 0-7 -> interrupts 32-39 */
    outb(0xA1, 0x28); /* IRQ 8-15 -> interrupts 40-47 */
    
    /* Set up cascade */
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    
    /* Set 8086 mode */
    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    
    /* Restore masks (unmask IRQ0 and IRQ1) */
    outb(0x21, mask1 & ~0x03); /* Unmask IRQ0 and IRQ1 */
    outb(0xA1, mask2);
    
    serial_write("[PIC] PIC remapped\r\n");
}

static void pit_init(uint32_t frequency) {
    serial_write("[PIT] Initializing PIT...\r\n");
    
    /* PIT frequency is 1193182 Hz */
    uint32_t divisor = 1193182 / frequency;
    
    /* Send command byte */
    outb(0x43, 0x36); /* Channel 0, lobyte/hibyte, rate generator */
    
    /* Send frequency divisor */
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
    
    serial_write("[PIT] PIT initialized\r\n");
}

/* External syscall test function */
extern void syscall_test(void);


/* Main kernel entry */
void kernel_main(void) {
    serial_init();
    serial_write("Copyright (c) 2026-2026 The Voder Project.\n");
    serial_write("VoderOS 1.0-GENERIC amd64\n");

    if (LIMINE_BASE_REVISION_SUPPORTED == 0) {
        serial_write("ERROR: Limine not supported\r\n");
        for (;;) __asm__ volatile ("hlt");
    }
    
    uint64_t hhdm = 0xFFFF800000000000;
    if (hhdm_request.response != NULL) {
        hhdm = hhdm_request.response->offset;
        serial_write("[OK] HHDM received\r\n");
    }
    boot_hhdm = hhdm;

    /* Exception handlers first: any fault in the VGA/framebuffer/CPU setup
       below must produce a visible panic instead of a silent triple fault. */
    idt_init();

    vga_init();
    fb_init(); /* as early as possible: panics must be visible on screen */

    boot_print("[BOOT] kernel entered\n", 0x0E);
    serial_write("[BOOT] kernel entered\r\n");

    /* NX/DEP, WP, SMEP and SSE; ASLR entropy source. */
    boot_print("[BOOT] CPU setup...\n", 0x0F);
    cpu_init_early();
    random_init();
    smp_early_init(); /* per-CPU GS base for the BSP */
    
    boot_print(" __      __         _               ____   _____ \n", 0x0B);
    fb_print(" \\ \\    / /        | |             / __ \\ / ____|\n", 0x0B);
    fb_print("  \\ \\  / /__   ____| | ___ _ __   | |  | | (___  \n", 0x0B);
    fb_print("   \\ \\/ / _ \\ / _  | |/ _ \\ '__|  | |  | |\\___ \\ \n", 0x03);
    fb_print("    \\  / (_) | (_| | |  __/ |     | |__| |____) |\n", 0x03);
    fb_print("     \\/ \\___/ \\__,_|_|\\___|_|      \\____/|_____/ \n", 0x03);
    fb_print("\n", 0x0F);
    boot_print(" Welcome to VoderOS v1.0 - NextGen Microkernel \n", 0x0E);
    fb_print("=================================================\n\n", 0x08);
    
    /* Initialize Physical Memory Manager */
    serial_write("[..] Initializing PMM\r\n");
    boot_print("Initializing PMM...\n", 0x0F);
    pmm_init(hhdm);
    serial_write("[OK] PMM initialized\r\n");
    boot_print("PMM initialized\n", 0x0A);
    
    /* Initialize Page Table Management */
    serial_write("[..] Initializing page tables\r\n");
    boot_print("Initializing page tables...\n", 0x0F);
    pagetable_init(hhdm);
    serial_write("[OK] Page tables initialized\r\n");
    boot_print("Page tables initialized\n", 0x0A);
    
    /* Initialize GDT with user segments for ring 3 */
    serial_write("[INFO] Initializing GDT with user segments\r\n");
    boot_print("Initializing GDT\n", 0x0E);
    gdt_init();
    serial_write("[OK] GDT initialized\r\n");
    boot_print("GDT OK\n", 0x0A);
    
    /* Initialize TSS for privilege switching */
    serial_write("[INFO] Initializing TSS\r\n");
    boot_print("Initializing TSS\n", 0x0E);
    tss_init();
    serial_write("[OK] TSS initialized\r\n");
    boot_print("TSS OK\n", 0x0A);

    /* gdt_load() reloads segment registers, which may reset the GS base on
       some CPUs. Restore the BSP's per-CPU pointer before interrupts start. */
    smp_early_init();
    
    
    /* IDT is already installed early; only the PIC/PIT remain. */
    pic_remap();
    pit_init(100); /* 100 Hz = 10ms per tick */

    /* Bring secondary CPUs online after the interrupt/GDT state is ready. */
    smp_init(hhdm);

    /* Initialize VFS and mount root filesystem */
    vfs_init();
    vfs_node_t *ramfs_root = ramfs_init();
    vfs_set_root(ramfs_root);
    
    // Initialize ATA PIO and mount FAT32 disk to /disk
    extern void ata_init(void);
    extern vfs_node_t *fat32_init(void);
    
    ata_init();
    vfs_node_t *fat32_root = fat32_init();
    if (fat32_root) {
        vfs_node_t *disk_dir = ramfs_create_node("disk", VFS_DIRECTORY);
        if (disk_dir) {
            ramfs_add_child(ramfs_root, disk_dir);
            // vfs_mount doesn't exist? We just replace the pointer
            disk_dir->type |= VFS_MOUNTPOINT;
            disk_dir->ptr = fat32_root;
        }
    }
    
    
    /* Load and execute init process in user mode */
    fb_print("\nLoading ash process...\n", 0x0E);
    serial_write("[INIT] Loading ash process\r\n");
    serial_write("[INIT] Validating embedded bash.elf\r\n");
    
    int init_valid = elf_validate(userspace_init_elf);
    if (init_valid == 0) {
        fb_print("Ash ELF validation: OK\n", 0x0A);
        serial_write("[INIT] Validation: OK\r\n");
        
        /* Create init process */
        serial_write("[INIT] Creating process structure...\r\n");
        process_t *init_proc = process_create("init", NULL);
        serial_write("[INIT] process_create() returned\r\n");
        
        /* Initialize kernel threads after init so they get PID 2 and 3 */
        serial_write("[..] Initializing kernel threads\r\n");
        fb_print("Initializing kernel threads...\n", 0x0F);
        
        /* Демо-потоки отправителя/приёмника убраны: они спамили строкой
           "[RTOS] Kernel thread received message!" каждые пару секунд и
           мешали выводу шелла. kqueue API остаётся для будущих задач. */
        
        serial_write("[OK] Kernel threads initialized\r\n");
        fb_print("Kernel threads initialized\n", 0x0A);
        if (init_proc == NULL) {
            fb_print("Failed to create ash process!\n", 0x0C);
            serial_write("[INIT] ERROR: Failed to create process\r\n");
            goto skip_init;
        }
        
        /* Load init ELF into process memory */
        serial_write("[INIT] Loading ash ELF into process memory...\r\n");
        int init_loaded = elf_load_process(init_proc, userspace_init_elf);
        
        if (init_loaded == 0) {
            fb_print("Init ELF loaded into process memory\n", 0x0A);
            serial_write("[INIT] Load: OK\r\n");
            
            /* Enable interrupts before switching to user mode */
            serial_write("[OK] Enabling interrupts\r\n");
            __asm__ volatile ("sti");
            serial_write("[OK] Interrupts enabled!\r\n");
            
            /* Execute init in user mode - THIS NEVER RETURNS */
            fb_print("Jumping to user mode (ring 3)...\n", 0x0E);
            serial_write("[INIT] Executing init in user mode (ring 3)...\r\n");
            
            process_execute_user(init_proc);
            
            /* Should never reach here */
            fb_print("ERROR: Returned from user mode!\n", 0x0C);
            serial_write("[INIT] ERROR: Returned from user mode!\r\n");
        } else {
            fb_print("Init ELF load failed!\n", 0x0C);
            serial_write("[INIT] Load: FAILED\r\n");
        }
    } else {
        fb_print("Init ELF validation failed!\n", 0x0C);
        serial_write("[INIT] Validation: FAILED\r\n");
    }
    /* If we get here, init wasn't found, validation failed, or failed to load */
skip_init:
    fb_print("\nKERNEL PANIC: Init not found or failed to load!\n", 0x0C);
    serial_write("PANIC: Init not found\r\n");
    
    /* Halt the system */
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
