export PREFIX=$(HOME)/tools/crc
export PATH:=$(PREFIX)/bin:$(PATH)

# Compiler & linker
ASM           = nasm
LIN           = i686-elf-ld
CC            = i686-elf-gcc

# Directory
SOURCE_FOLDER = src
OUTPUT_FOLDER = bin
ISO_NAME      = OS2025

# Flags
WARNING_CFLAG = -Wall -Wextra -Werror
DEBUG_CFLAG   = -fshort-wchar -g
STRIP_CFLAG   = -nostdlib -fno-stack-protector -nostartfiles -nodefaultlibs -ffreestanding
CFLAGS        = $(DEBUG_CFLAG) $(WARNING_CFLAG) $(STRIP_CFLAG) -m32 -c -I$(SOURCE_FOLDER)
AFLAGS        = -f elf32 -g -F dwarf
LFLAGS        = -T $(SOURCE_FOLDER)/linker.ld -melf_i386
DISK_NAME = storage

disk: 
	@qemu-img create -f raw $(OUTPUT_FOLDER)/$(DISK_NAME).bin 16M

run: 
	@if [ ! -f $(OUTPUT_FOLDER)/$(DISK_NAME).bin ]; then \
		qemu-img create -f raw $(OUTPUT_FOLDER)/$(DISK_NAME).bin 16M; \
	fi
	@qemu-system-i386 -audiodev pa,id=speaker -machine pcspk-audiodev=speaker \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso 

debug: all
	@if [ ! -f $(OUTPUT_FOLDER)/$(DISK_NAME).bin ]; then \
		qemu-img create -f raw $(OUTPUT_FOLDER)/$(DISK_NAME).bin 16M; \
	fi
	@echo "RUNNING IN GDB"
	@qemu-system-i386 -drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk -cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso -s -S

all: build
build: disk iso insert-user-apps 
	genisoimage -R                   \
		-b boot/grub/grub1         \
		-no-emul-boot              \
		-boot-load-size 4          \
		-A os                      \
		-input-charset utf8        \
		-quiet                     \
		-boot-info-table           \
		-o $(OUTPUT_FOLDER)/$(ISO_NAME).iso \
		$(OUTPUT_FOLDER)/iso
	@rm -r $(OUTPUT_FOLDER)/iso/
clean:
	rm -rf *.o *.iso $(OUTPUT_FOLDER)/kernel
# 	removes storage.bin
	rm -f $(OUTPUT_FOLDER)/$(DISK_NAME).bin
	rm -f $(OUTPUT_FOLDER)/*
test: all
	@qemu-system-i386 -drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk -cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Use this to compile multiple C files
# CFILES := $(wildcard $(SOURCE_FOLDER)/**/*.c $(SOURCE_FOLDER)/*.c)
# COBJS  := $(patsubst $(SOURCE_FOLDER)/%.c,$(OUTPUT_FOLDER)/%.o,$(CFILES))

# kernel:
# 	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/kernel-entrypoint.s -o $(OUTPUT_FOLDER)/kernel-entrypoint.o
# 	@$(CC) $(CFLAGS) -c $(CFILES)
# 	@mv *.o $(OUTPUT_FOLDER)/
# 	@$(LIN) $(LFLAGS) $(OUTPUT_FOLDER)/*.o -o $(OUTPUT_FOLDER)/kernel
# 	@echo Linking object files and generate elf32...

kernel:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/kernel-entrypoint.s -o $(OUTPUT_FOLDER)/kernel-entrypoint.o
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/intsetup.s -o $(OUTPUT_FOLDER)/intsetup.o
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/context-switch.s -o $(OUTPUT_FOLDER)/context-switch.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/kernel.c -o $(OUTPUT_FOLDER)/kernel.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/gdt.c -o $(OUTPUT_FOLDER)/gdt.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/framebuffer.c -o $(OUTPUT_FOLDER)/framebuffer.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/portio.c -o $(OUTPUT_FOLDER)/portio.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/interrupt/idt.c -o $(OUTPUT_FOLDER)/idt.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/interrupt/interrupt.c -o $(OUTPUT_FOLDER)/interrupt.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/keyboard.c -o $(OUTPUT_FOLDER)/keyboard.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/driver/disk.c -o $(OUTPUT_FOLDER)/disk.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/driver/cmos.c -o $(OUTPUT_FOLDER)/cmos.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/driver/speaker.c -o $(OUTPUT_FOLDER)/speaker.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/filesystem/ext2.c -o $(OUTPUT_FOLDER)/ext2.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/stdlib/string.c -o $(OUTPUT_FOLDER)/string.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/memory/paging.c -o $(OUTPUT_FOLDER)/paging.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/process/process.c -o $(OUTPUT_FOLDER)/process.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/process/scheduler.c -o $(OUTPUT_FOLDER)/scheduler.o
	@$(CC) $(CFLAGS) $(SOURCE_FOLDER)/user/user-syscall.c -o $(OUTPUT_FOLDER)/user-syscall.o

	@$(LIN) $(LFLAGS) \
		$(OUTPUT_FOLDER)/kernel-entrypoint.o \
		$(OUTPUT_FOLDER)/intsetup.o \
		$(OUTPUT_FOLDER)/context-switch.o \
		$(OUTPUT_FOLDER)/kernel.o \
		$(OUTPUT_FOLDER)/gdt.o \
		$(OUTPUT_FOLDER)/framebuffer.o \
		$(OUTPUT_FOLDER)/portio.o \
		$(OUTPUT_FOLDER)/idt.o \
		$(OUTPUT_FOLDER)/interrupt.o \
		$(OUTPUT_FOLDER)/keyboard.o \
		$(OUTPUT_FOLDER)/disk.o \
		$(OUTPUT_FOLDER)/cmos.o \
		$(OUTPUT_FOLDER)/speaker.o \
		$(OUTPUT_FOLDER)/ext2.o \
		$(OUTPUT_FOLDER)/string.o \
		$(OUTPUT_FOLDER)/paging.o \
		$(OUTPUT_FOLDER)/process.o \
		$(OUTPUT_FOLDER)/scheduler.o \
        -o $(OUTPUT_FOLDER)/kernel
	@echo Linking object files and generate elf32...
	@rm -f *.o

inserter:
	@gcc -Wno-builtin-declaration-mismatch -g -I$(SOURCE_FOLDER) \
		$(SOURCE_FOLDER)/stdlib/string.c \
		$(SOURCE_FOLDER)/filesystem/ext2.c \
		$(SOURCE_FOLDER)/external/external-inserter.c \
		-o $(OUTPUT_FOLDER)/inserter

iso: kernel
	@mkdir -p $(OUTPUT_FOLDER)/iso/boot/grub
	@cp $(OUTPUT_FOLDER)/kernel     $(OUTPUT_FOLDER)/iso/boot/
	@cp other/grub1                 $(OUTPUT_FOLDER)/iso/boot/grub/
	@cp $(SOURCE_FOLDER)/menu.lst   $(OUTPUT_FOLDER)/iso/boot/grub/
	
user-shell:
	@$(ASM) -f elf32 $(SOURCE_FOLDER)/crt0.s -o $(OUTPUT_FOLDER)/crt0.o
	@$(CC) $(CFLAGS) -fno-pie -c \
		$(SOURCE_FOLDER)/user/user-shell.c -o $(OUTPUT_FOLDER)/user-shell.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -m elf_i386 \
        $(OUTPUT_FOLDER)/crt0.o $(OUTPUT_FOLDER)/user-shell.o -o $(OUTPUT_FOLDER)/shell
	@echo Linking object shell object files and generate flat binary...
	@size --target=binary $(OUTPUT_FOLDER)/shell

insert-user-apps: inserter user-shell what clock donut axelf birthday
	@echo Inserting user apps into root directory...
	@cd $(OUTPUT_FOLDER); ./inserter shell 1 $(DISK_NAME).bin
	@cd $(OUTPUT_FOLDER); ./inserter what 1 $(DISK_NAME).bin
	@cd $(OUTPUT_FOLDER); ./inserter clock 1 $(DISK_NAME).bin
	@cd $(OUTPUT_FOLDER); ./inserter donut 1 $(DISK_NAME).bin
	@cd $(OUTPUT_FOLDER); ./inserter axelf 1 $(DISK_NAME).bin
	@cd $(OUTPUT_FOLDER); ./inserter birthday 1 $(DISK_NAME).bin

clock:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/crt0.s -o crt0.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/clock.c -o clock.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/stdlib/string.c -o string.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/user-syscall.c -o user-syscall.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=binary \
		crt0.o clock.o string.o user-syscall.o -o $(OUTPUT_FOLDER)/clock
	@echo Linking object shell object files and generate flat binary...
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=elf32-i386 \
		crt0.o clock.o string.o user-syscall.o -o $(OUTPUT_FOLDER)/clock_elf
	@echo Linking object shell object files and generate ELF32 for debugging...
	@size --target=binary $(OUTPUT_FOLDER)/shell
	@rm -f *.o

insert-clock: inserter clock
	@echo Inserting clock into root directory...
	@cd $(OUTPUT_FOLDER); ./inserter clock 1 $(DISK_NAME).bin

insert-shell: inserter user-shell
	@echo Inserting shell into root directory...
	@cd $(OUTPUT_FOLDER); ./inserter shell 1 $(DISK_NAME).bin

hello:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/crt0.s -o crt0.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/hello.c -o hello.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/user-syscall.c -o user-syscall.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=binary \
        crt0.o hello.o user-syscall.o -o $(OUTPUT_FOLDER)/hello
	@rm -f *.o

donut:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/crt0.s -o crt0.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/donut.c -o donut.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/user-syscall.c -o user-syscall.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=binary \
        crt0.o donut.o user-syscall.o -o $(OUTPUT_FOLDER)/donut
	@rm -f *.o

what:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/crt0.s -o crt0.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/what.c -o what.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/user-syscall.c -o user-syscall.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=binary \
        crt0.o what.o user-syscall.o -o $(OUTPUT_FOLDER)/what
	@rm -f *.o

axelf:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/crt0.s -o crt0.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/axelf.c -o axelf.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/user-syscall.c -o user-syscall.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=binary \
        crt0.o axelf.o user-syscall.o -o $(OUTPUT_FOLDER)/axelf
	@rm -f *.o

birthday:
	@$(ASM) $(AFLAGS) $(SOURCE_FOLDER)/crt0.s -o crt0.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/birthday.c -o birthday.o
	@$(CC)  $(CFLAGS) -fno-pie $(SOURCE_FOLDER)/user/user-syscall.c -o user-syscall.o
	@$(LIN) -T $(SOURCE_FOLDER)/user/user-linker.ld -melf_i386 --oformat=binary \
        crt0.o birthday.o user-syscall.o -o $(OUTPUT_FOLDER)/birthday
	@rm -f *.o

# TODO: Create ISO image
