; NovaOS Hybrid MBR -- minimal EDD MBR (<= 446 bytes + 64B partition table + 0xAA55)
[bits 16]
[org 0x600]
entry:
  cli
  cld
  xor ax, ax
  mov ds, ax
  mov es, ax
  mov ss, ax
  mov sp, 0x7C00
  sti
  mov si, 0x7C00
  mov di, 0x600
  mov cx, 256
  rep movsw
  jmp 0x0000:main
main:
  mov [drv], dl
  mov si, 0x7BE
  mov cx, 4
.find:
  cmp byte [si], 0x80
  je .found
  add si, 16
  loop .find
.halt:
  cli
  hlt
  jmp .halt
.found:
  mov eax, [si+8]
  mov [dap_lba], eax
  mov si, dap
  mov ah, 0x42
  mov dl, [drv]
  int 0x13
  jc .halt
  cmp word [0x7DFE], 0xAA55
  jne .halt
  mov dl, [drv]
  jmp 0x0000:0x7C00

drv db 0
dap:
  db 16, 0
  dw 40
  dw 0x7C00, 0x0000
dap_lba:
  dd 0, 0

times 446-($-$$) db 0
times 64 db 0
dw 0xAA55
