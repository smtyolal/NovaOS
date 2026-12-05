; NovaOS v0.2 — korumalı moda geçiş (32-bit), C çekirdeğe zıplar
; Girdi: BIOS tarafından 0x7C00'a yüklenmiş durumdayız.
; Yapar: A20 aç, GDT kur, CR0.PE=1, far-jump, 32-bit'te kernel_main çağır.
[org 0x7c00]
[bits 16]
  cli
  xor ax, ax
  mov ds, ax
  mov ss, ax
  mov sp, 0x7c00
  ; A20 (fast gate)
  in al, 0x92
  or al, 2
  out 0x92, al
  ; GDT yükle
  lgdt [gdt_desc]
  mov eax, cr0
  or eax, 1
  mov cr0, eax
  jmp 0x08:pm_start
[bits 32]
pm_start:
  mov ax, 0x10
  mov ds, ax
  mov es, ax
  mov ss, ax
  mov esp, 0x90000
  extern kernel_main
  call kernel_main
hang:
  hlt
  jmp hang
; --- GDT: null, code (4GB flat), data (4GB flat)
gdt_start:
  dq 0
  dw 0xFFFF, 0x0000, 0x9A00, 0x00CF
  dw 0xFFFF, 0x0000, 0x9200, 0x00CF
gdt_desc:
  dw gdt_desc - gdt_start - 1
  dd gdt_start
times 510-($-$$) db 0
dw 0xaa55
