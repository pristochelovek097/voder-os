# Userspace programs Makefile

CC = gcc
CXX = g++
LD = ld
AR = ar

CFLAGS = -Wall -Wextra -std=gnu11 -ffreestanding -fno-stack-protector \
         -fPIE -mno-red-zone -nostdlib -O2 -Iulibc/include
CXXFLAGS = -Wall -Wextra -std=gnu++17 -ffreestanding -fno-stack-protector \
           -fPIE -mno-red-zone -nostdlib -O2 -Iulibc/include -fno-exceptions -fno-rtti
LDFLAGS = -nostdlib -pie -z max-page-size=0x1000 -T user.ld

ULIBC_SRC = $(wildcard ulibc/src/*.c)
ULIBC_OBJ = $(patsubst ulibc/src/%.c, ulibc/obj/%.o, $(ULIBC_SRC))
ULIBC_ASM = $(wildcard ulibc/src/*.S)
ULIBC_ASM_OBJ = $(patsubst ulibc/src/%.S, ulibc/obj/%.o, $(ULIBC_ASM))

all: ulibc.a hello.elf init.elf bash.elf gui.elf fractal.elf

ulibc/obj/%.o: ulibc/src/%.c
	@mkdir -p ulibc/obj
	$(CC) $(CFLAGS) -c $< -o $@

ulibc/obj/%.o: ulibc/src/%.S
	@mkdir -p ulibc/obj
	$(CC) $(CFLAGS) -c $< -o $@

ulibc.a: $(ULIBC_OBJ) $(ULIBC_ASM_OBJ)
	$(AR) rcs $@ $^

hello.elf: hello.o ulibc.a
	$(LD) $(LDFLAGS) -u _start -o $@ hello.o ulibc.a

hello.o: hello.c
	$(CC) $(CFLAGS) -c $< -o $@

init.elf: init.o ulibc.a
	$(LD) $(LDFLAGS) -u _start -o $@ init.o ulibc.a

init.o: init.c
	$(CC) $(CFLAGS) -c $< -o $@

bash.elf: bash.o shell_cmds.o ulibc.a
	$(LD) $(LDFLAGS) -u _start -o $@ bash.o shell_cmds.o ulibc.a

bash.o: bash.c shell_cmds.h
	$(CC) $(CFLAGS) -c $< -o $@

shell_cmds.o: shell_cmds.c shell_cmds.h
	$(CC) $(CFLAGS) -c $< -o $@

gui.elf: gui.o ulibc.a
	$(LD) $(LDFLAGS) -u _start -o $@ gui.o ulibc.a

gui.o: gui.c
	$(CC) $(CFLAGS) -c $< -o $@

fractal.elf: fractal.o ulibc.a
	$(LD) $(LDFLAGS) -u _start -o $@ fractal.o ulibc.a

fractal.o: fractal.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf *.o *.elf ulibc.a ulibc/obj

.PHONY: all clean
