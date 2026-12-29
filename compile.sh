#!/bin/bash
set -e
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/kernel-init.c  -o build/kernel-init.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/pmm.c  -o build/pmm.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/idt.c  -o build/idt.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/keyboard.c  -o build/keyboard.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/console.c  -o build/console.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/kheap.c  -o build/kheap.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/vmm.c  -o build/vmm.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/thread-man.c  -o build/thread-man.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -fexec-charset=CP437 -c kernel/kernel-terminal.c  -o build/kernel-terminal.o

gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/driver/hid/ps2_kb.c  -o build/ps2_kb.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/driver/blockdevice/ata_disk.c  -o build/ata_disk.o
gcc -g -m64 -mno-red-zone -mno-sse -mno-mmx -std=gnu11 -ffreestanding -fno-stack-protector -fcf-protection=none -fno-stack-clash-protection -O2 -Wall -Wextra -mcmodel=kernel -fno-pic -fno-pie -c kernel/driver/filesystem/fat.c  -o build/fat_fs.o

nasm -g -F dwarf -f elf64 kernel/init.asm -o build/init.o
nasm -g -F dwarf -f elf64 kernel/isr-init.asm -o build/isr-init.o
nasm -g -F dwarf -f elf64 kernel/switch-thread.asm -o build/switch-thread.o

ld -m elf_x86_64 -T linker.ld -o kernel.elf build/init.o build/kernel-init.o build/pmm.o build/isr-init.o build/idt.o build/console.o build/ps2_kb.o build/keyboard.o build/vmm.o build/kheap.o build/thread-man.o build/switch-thread.o build/kernel-terminal.o build/ata_disk.o build/fat_fs.o
mv kernel.elf isodir/boot
grub-mkrescue -o os.iso isodir
qemu-system-x86_64 -d int,cpu_reset -D qemu.log -no-reboot -cdrom os.iso -boot d -chardev stdio,id=ser0,logfile=latest.log -serial chardev:ser0 -drive file=disk.img,format=raw,if=ide,index=0,media=disk