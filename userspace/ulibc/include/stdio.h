#ifndef _STDIO_H
#define _STDIO_H

#include <stdarg.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

int printf(const char *format, ...);
int putchar(int c);
int puts(const char *s);

#endif
