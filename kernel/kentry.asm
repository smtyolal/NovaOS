; NovaOS v0.4 — cekirdek girisi (ld ile 0x10000'e baglanir)
[bits 32]
global kentry
extern kernel_main
extern _bss_start
extern _bss_end
section .text
kentry:
  mov esp, 0x90000
  ; BSS sifirla (hizli: rep stosb)
  mov edi, _bss_start
  mov ecx, _bss_end
  sub ecx, edi
  jbe .nobss
  xor eax, eax
  cld
  rep stosb
.nobss:
  call kernel_main
  cli
.hang:
  hlt
  jmp .hang
