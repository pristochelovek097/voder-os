# Voder OS Makefile

# Toolchain
CC = gcc
CXX = g++
AS = nasm
LD = ld
AR = ar

# Flags
CFLAGS = -Wall -Wextra -std=gnu11 -ffreestanding -fno-stack-protector \
         -fno-pic -mno-red-zone -mcmodel=kernel -O2 -pipe \
         -mno-mmx -mno-sse -mno-sse2 -mgeneral-regs-only
CXXFLAGS = -Wall -Wextra -std=gnu++17 -ffreestanding -fno-stack-protector \
           -fno-pic -mno-red-zone -mcmodel=kernel -fno-exceptions -fno-rtti -O2 -pipe
ASFLAGS = -f elf64
LDFLAGS = -nostdlib -static -z max-page-size=0x1000 -T kernel/linker.ld

# Directories
KERNEL_DIR = kernel
LIBC_DIR = libc
INIT_DIR = init
BUILD_DIR = build
ISO_DIR = iso

# Kernel sources (use kernel_preemptive.c - preemptive scheduler with timer interrupts)
KERNEL_C_SRC = $(filter-out $(KERNEL_DIR)/kernel_simple_sched.c \
                $(KERNEL_DIR)/scheduler.c \
                $(KERNEL_DIR)/test_processes.c $(KERNEL_DIR)/terminal.c \
                $(KERNEL_DIR)/vmm.c $(KERNEL_DIR)/idt.c $(KERNEL_DIR)/interrupt.c, \
                $(wildcard $(KERNEL_DIR)/*.c) $(wildcard $(KERNEL_DIR)/*/*.c))
KERNEL_ASM_SRC = $(filter-out $(KERNEL_DIR)/context_switch.asm $(KERNEL_DIR)/isr.asm, $(wildcard $(KERNEL_DIR)/*.asm))
KERNEL_CXX_SRC = $(wildcard $(KERNEL_DIR)/*.cpp) $(wildcard $(KERNEL_DIR)/*/*.cpp)

KERNEL_C_OBJ = $(patsubst $(KERNEL_DIR)/%.c, $(BUILD_DIR)/kernel/%.o, $(KERNEL_C_SRC))
KERNEL_CXX_OBJ = $(patsubst $(KERNEL_DIR)/%.cpp, $(BUILD_DIR)/kernel/%.o, $(KERNEL_CXX_SRC))
KERNEL_ASM_OBJ = $(patsubst $(KERNEL_DIR)/%.asm, $(BUILD_DIR)/kernel/%.o, $(KERNEL_ASM_SRC))

KERNEL_OBJ = $(KERNEL_C_OBJ) $(KERNEL_CXX_OBJ) $(KERNEL_ASM_OBJ)

# Libc sources
LIBC_C_SRC = $(wildcard $(LIBC_DIR)/*.c)
LIBC_OBJ = $(patsubst $(LIBC_DIR)/%.c, $(BUILD_DIR)/libc/%.o, $(LIBC_C_SRC))

# Targets
.PHONY: all clean iso run userspace

all: userspace kernel/init_elf.h $(BUILD_DIR)/kernel.elf $(BUILD_DIR)/kernel_smp.elf

# Userspace ELF-образы: ядро встраивает их в ramfs (/bin)
USERSPACE_ELFS = userspace/bash.elf userspace/init.elf userspace/fractal.elf

userspace:
	make -C userspace

kernel/init_elf.h: $(USERSPACE_ELFS) tools/embed.py
	python3 tools/embed.py \
		userspace_bash_elf=userspace/bash.elf \
		userspace_init_elf=userspace/init.elf \
		userspace_fractal_elf=userspace/fractal.elf > $@

$(BUILD_DIR)/kernel/kernel_preemptive.o: kernel/init_elf.h

# Kernel compilation
$(BUILD_DIR)/kernel/%.o: $(KERNEL_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(KERNEL_DIR)/include -I$(LIBC_DIR)/include -c $< -o $@

# Special rules for files that need -O0 to avoid optimization issues
$(BUILD_DIR)/kernel/ramfs.o: $(KERNEL_DIR)/ramfs.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -O0 -I$(KERNEL_DIR)/include -I$(LIBC_DIR)/include -c $< -o $@

$(BUILD_DIR)/kernel/elf.o: $(KERNEL_DIR)/elf.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -O0 -I$(KERNEL_DIR)/include -I$(LIBC_DIR)/include -c $< -o $@

# Conservative SMP variant: same kernel, but APs only park (no LAPIC/IPI).
$(BUILD_DIR)/kernel/smp_smp.o: $(KERNEL_DIR)/smp.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DVODER_ENABLE_SMP=1 -DVODER_SMP_MINIMAL=1 \
		-I$(KERNEL_DIR)/include -I$(LIBC_DIR)/include -c $< -o $@

$(BUILD_DIR)/kernel/%.o: $(KERNEL_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -I$(KERNEL_DIR)/include -I$(LIBC_DIR)/include -c $< -o $@

$(BUILD_DIR)/kernel/%.o: $(KERNEL_DIR)/%.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

# Libc compilation
$(BUILD_DIR)/libc/%.o: $(LIBC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(LIBC_DIR)/include -c $< -o $@

$(BUILD_DIR)/libc.a: $(LIBC_OBJ)
	$(AR) rcs $@ $^

# Kernel linking
$(BUILD_DIR)/kernel.elf: $(KERNEL_OBJ) $(BUILD_DIR)/libc.a
	$(LD) $(LDFLAGS) -o $@ $(KERNEL_OBJ) $(BUILD_DIR)/libc.a

$(BUILD_DIR)/kernel_smp.elf: $(filter-out $(BUILD_DIR)/kernel/smp.o,$(KERNEL_OBJ)) \
                             $(BUILD_DIR)/kernel/smp_smp.o $(BUILD_DIR)/libc.a
	$(LD) $(LDFLAGS) -o $@ $^

# Native Limine installer (the release ships only limine.exe for Windows)
LIMINE_INSTALL = $(CURDIR)/tools/limine_install

$(LIMINE_INSTALL): limine/limine.c limine/limine-bios-hdd.h
	$(CC) -O2 -Ilimine -o $@ limine/limine.c

# ISO creation
iso: $(BUILD_DIR)/kernel.elf $(BUILD_DIR)/kernel_smp.elf $(LIMINE_INSTALL)
	@mkdir -p $(ISO_DIR)/boot $(ISO_DIR)/boot/limine $(ISO_DIR)/EFI/BOOT
	@cp $(BUILD_DIR)/kernel.elf $(ISO_DIR)/boot/
	@cp $(BUILD_DIR)/kernel_smp.elf $(ISO_DIR)/boot/
	@cp limine.cfg $(ISO_DIR)/boot/limine/
	@if [ ! -f limine/limine-bios.sys ]; then \
		echo "Downloading Limine..."; \
		git clone https://github.com/limine-bootloader/limine.git --branch=v7.x-binary --depth=1; \
	fi
	@cp limine/limine-bios.sys limine/limine-bios-cd.bin limine/limine-uefi-cd.bin $(ISO_DIR)/boot/limine/
	@cp limine/BOOTX64.EFI $(ISO_DIR)/EFI/BOOT/
	@xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin \
		-no-emul-boot -boot-load-size 4 -boot-info-table \
		--efi-boot boot/limine/limine-uefi-cd.bin \
		-efi-boot-part --efi-boot-image --protective-msdos-label \
		$(ISO_DIR) -o $(BUILD_DIR)/voder.iso
	@$(LIMINE_INSTALL) bios-install $(BUILD_DIR)/voder.iso
	@echo "ISO created: $(BUILD_DIR)/voder.iso"

disk:
	@echo "Creating FAT32 disk image..."
	@dd if=/dev/zero of=$(BUILD_DIR)/disk.img bs=1M count=32 2>/dev/null
	@mkfs.fat -F 32 $(BUILD_DIR)/disk.img
	@mcopy -i $(BUILD_DIR)/disk.img userspace/hello.elf ::/HELLO.ELF
	@mcopy -i $(BUILD_DIR)/disk.img userspace/gui.sh ::/GUI.SH
	@mcopy -i $(BUILD_DIR)/disk.img userspace/gui.elf ::/GUI.ELF

run: iso disk
	qemu-system-x86_64 -cdrom $(BUILD_DIR)/voder.iso -drive file=$(BUILD_DIR)/disk.img,format=raw,index=0,media=disk -boot d -m 256M -serial stdio

clean:
	rm -rf $(BUILD_DIR) $(ISO_DIR)/boot $(ISO_DIR)/EFI
