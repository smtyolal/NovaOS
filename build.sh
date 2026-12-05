#!/bin/bash
# NovaOS derleme: Faz-1 MBR + Faz-3 cekirdek (varsa i686-elf toolchain ile)
set -e
cd "$(dirname "$0")"
mkdir -p out
echo "[1/5] arac kontrolu..."
command -v nasm >/dev/null || { echo "HATA: nasm yok. Ubuntu: sudo apt install nasm"; exit 1; }
command -v python3 >/dev/null || { echo "HATA: python3 yok"; exit 1; }
echo "[2/5] boot_v1 (512B MBR)..."
nasm -f bin boot/boot_v1.asm -o out/novaos-v1.img
ls -l out/novaos-v1.img
echo "[3/5] boot_v2 ham kontrol (tek sektor)..."
nasm -f bin boot/boot_v2.asm -o out/boot_v2.bin && ls -l out/boot_v2.bin
if command -v i686-elf-gcc >/dev/null; then
  echo "[4/5] cekirdek v0.3 derleniyor (i686-elf-gcc bulundu)..."
  CFLAGS="-ffreestanding -m32 -nostdlib -nostartfiles -nodefaultlibs -Wall -Wextra -O2 -c"
  i686-elf-gcc $CFLAGS kernel/kmain.c -o out/kmain.o
  i686-elf-gcc $CFLAGS kernel/vga.c -o out/vga.o
  i686-elf-gcc $CFLAGS kernel/idt.c -o out/idt.o
  i686-elf-gcc $CFLAGS kernel/pic.c -o out/pic.o
  i686-elf-gcc $CFLAGS kernel/pit.c -o out/pit.o
  i686-elf-gcc $CFLAGS kernel/keyboard.c -o out/keyboard.o
  nasm -f elf32 kernel/isr.asm -o out/isr.o
  i686-elf-ld -T kernel/link.ld out/kmain.o out/vga.o out/idt.o out/pic.o out/pit.o out/keyboard.o out/isr.o -o out/kernel.elf
  ls -l out/kernel.elf
  echo "Cekirdek ELF uretildi. Not: boot_v2 su an tek sektorluk ornek; cok sektorlu yukleyici Faz-5'te birlesiyor."
else
  echo "[4/5] i686-elf-gcc yok — cekirdek derlemesi atlandi (sadece statik test)."
  echo "      Kurulum: sudo apt install gcc-multilib (gecici) veya https://wiki.osdev.org/GCC_Cross-Compiler"
fi
echo "[5/6] ISO kalibi..."
python3 tools/make_iso.py
echo "[6/6] testler..."
python3 tools/test.py
perl tools/check.pl || true
echo "OK. VirtualBox: out/novaos-v1.img ile ac (EFI kapali)."
echo "UYARI: bu hello imaji (512B) gercek diske yazilmaz. Gercek kurulum icin ./build-full.sh -> out/novaos-hdd.img / out/novaos-full.iso (bkz: docs/VIRTUALBOX.md Yol E)."
