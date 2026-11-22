#ifndef _SETJMP_H
#define _SETJMP_H

typedef struct {
    unsigned long long registers[8];
} jmp_buf[1];

int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val);

#endif
