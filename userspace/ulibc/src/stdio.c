#include "stdio.h"
#include "unistd.h"
#include "string.h"
#include <stdarg.h>

int putchar(int c) {
    char ch = (char)c;
    return write(STDOUT_FILENO, &ch, 1);
}

int puts(const char *s) {
    write(STDOUT_FILENO, s, strlen(s));
    return putchar('\n');
}

static void print_uint(unsigned int val, int base) {
    char buf[32];
    int i = 0;
    
    if (val == 0) {
        putchar('0');
        return;
    }
    
    while (val > 0) {
        int rem = val % base;
        buf[i++] = (rem < 10) ? (rem + '0') : (rem - 10 + 'a');
        val /= base;
    }
    
    while (i > 0) {
        putchar(buf[--i]);
    }
}

static void print_int(int val, int base) {
    if (val < 0 && base == 10) {
        putchar('-');
        val = -val;
    }
    print_uint((unsigned int)val, base);
}

int printf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    
    int written = 0;
    
    for (const char *p = format; *p != '\0'; p++) {
        if (*p != '%') {
            putchar(*p);
            written++;
            continue;
        }
        
        p++;
        switch (*p) {
            case 'd': {
                int val = va_arg(args, int);
                print_int(val, 10);
                break;
            }
            case 'u': {
                unsigned int val = va_arg(args, unsigned int);
                print_uint(val, 10);
                break;
            }
            case 'x': {
                unsigned int val = va_arg(args, unsigned int);
                print_uint(val, 16);
                break;
            }
            case 's': {
                char *s = va_arg(args, char *);
                if (!s) s = "(null)";
                write(STDOUT_FILENO, s, strlen(s));
                break;
            }
            case 'c': {
                int c = va_arg(args, int);
                putchar(c);
                break;
            }
            case '%':
                putchar('%');
                break;
            default:
                putchar('%');
                putchar(*p);
                break;
        }
    }
    
    va_end(args);
    return written;
}
