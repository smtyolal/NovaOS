#!/bin/bash
# NovaOS tam derleme: yukleyici + MBR'lar + v0.8 cekirdek -> IMG + HDD + GERCEK ISO
set -e
cd "$(dirname "$0")"
mkdir -p out
echo "[1/8] nasm kontrolu..."
command -v nasm >/dev/null || { echo "HATA: nasm yok"; exit 1; }
command -v gcc -m32 -fno-pie -fno-stack-protector >/dev/null || { echo "HATA: gcc -m32 -fno-pie -fno-stack-protector yok (bkz: wiki.osdev.org/GCC_Cross-Compiler)"; exit 1; }
echo "[2/8] loader_v2 (4096B) + MBR'lar (512B)..."
nasm -f bin boot/loader_v2.asm -o out/loader.bin
[ "$(stat -c%s out/loader.bin)" = "4096" ] || { echo "HATA: loader 4096 degil"; exit 1; }
nasm -f bin boot/mbr.asm -o out/mbr.bin
[ "$(stat -c%s out/mbr.bin)" = "512" ] || { echo "HATA: mbr 512 degil"; exit 1; }
nasm -f bin boot/hybrid.asm -o out/hybrid.bin
[ "$(stat -c%s out/hybrid.bin)" = "512" ] || { echo "HATA: hybrid 512 degil"; exit 1; }
echo "[2b/8] kurulum MBR gomusu..."
python3 tools/embed_mbr.py
echo "[3/8] cekirdek..."
C="-ffreestanding -m32 -nostdlib -nostartfiles -nodefaultlibs -Wall -Wextra -O2 -Ikernel -c"
gcc -m32 -fno-pie -fno-stack-protector $C kernel/kmain.c -o out/kmain.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/vga.c -o out/vga.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/idt.c -o out/idt.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/pic.c -o out/pic.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/pit.c -o out/pit.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/keyboard.c -o out/keyboard.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/paging.c -o out/paging.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/heap.c -o out/heap.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/selftest.c -o out/selftest.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/sched.c -o out/sched.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ata.c -o out/ata.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/fat.c -o out/fat.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/serial.c -o out/serial.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/gdt.c -o out/gdt.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/syscall.c -o out/syscall.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/elf.c -o out/elf.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/user.c -o out/user.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/fs/nova_vfs.c -o out/nova_vfs.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/fs/nova_fatwr.c -o out/nova_fatwr.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/fs/nova_path.c -o out/nova_path.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/fs/nova_novafs.c -o out/nova_novafs.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/drv/nova_pci.c -o out/nova_pci.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ui/nova_console.c -o out/nova_console.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ui/nova_win.c -o out/nova_win.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ui/nova_fb.c -o out/nova_fb.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ui/nova_mouse.c -o out/nova_mouse.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ui/nova_desk.c -o out/nova_desk.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/ui/nova_setup.c -o out/nova_setup.o
gcc -m32 -fno-pie -fno-stack-protector $C kernel/lib/nova_string.c -o out/nova_string.o
nasm -f elf32 kernel/user.asm -o out/user_asm.o
nasm -f elf32 kernel/isr.asm -o out/isr.o
nasm -f elf32 kernel/ctx.asm -o out/ctx.o
nasm -f elf32 kernel/kentry.asm -o out/kentry.o
nasm -f elf32 kernel/mem_fast.asm -o out/mem_fast.o
ld -m elf_i386 -T kernel/link.ld out/kentry.o out/kmain.o out/vga.o out/idt.o out/pic.o out/pit.o out/keyboard.o out/paging.o out/heap.o out/selftest.o out/sched.o out/ata.o out/fat.o out/serial.o out/gdt.o out/syscall.o out/elf.o out/user.o out/nova_vfs.o out/nova_fatwr.o out/nova_path.o out/nova_novafs.o out/nova_pci.o out/nova_console.o out/nova_win.o out/nova_fb.o out/nova_mouse.o out/nova_desk.o out/nova_setup.o out/nova_string.o out/isr.o out/ctx.o out/user_asm.o out/mem_fast.o -o out/kernel.elf
objcopy -O binary out/kernel.elf out/kernel_raw.bin
ls -l out/kernel.elf out/kernel_raw.bin
echo "[4/8] paketle (IMG+HDD+GERCEK ISO)..."
python3 tools/make_full.py
echo "[5/8] hello kalibi (gerileme)..."
nasm -f bin boot/boot_v1.asm -o out/novaos-v1.img
python3 tools/make_iso.py
echo "[6/8] gercek-kalip dogrulama..."
python3 tools/verify_iso.py
echo "[7/8] testler + dagitim..."
python3 tools/test.py
perl tools/check.pl || true
python3 tools/publish_dist.py
echo "[8/8] OK: out/novaos-full.img (ham) + out/novaos-hdd.img (kurulum) + out/novaos-full.iso (GERCEK ISO)."
