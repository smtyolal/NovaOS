#!/bin/bash
# NovaOS yerel derleme — capraz derleyici DERLEMEDEN, sistem gcc ile.
# WSL/Ubuntu'da tek komut: sudo apt install -y nasm gcc-multilib python3 && ./build-native.sh
# Neden calisir? Cekirdek freestanding (-m32 -nostdlib): uretilen kod ayni.
# Not: sistem gcc -m32 varsayilani (CMOV/SSE2) 2001-sonrasi CPU ister (VBox OK).
set -e
cd "$(dirname "$0")"
command -v nasm >/dev/null || { echo "HATA: nasm yok (sudo apt install nasm)"; exit 1; }
if ! echo 'int main(void){return 0;}' | gcc -m32 -x c - -o /dev/null 2>/dev/null; then
  echo "HATA: gcc -m32 calismiyor (sudo apt install gcc-multilib)"; exit 1
fi
export CROSS_PREFIX=""
exec ./build-full.sh
