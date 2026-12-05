; NovaOS v0.1 — 512 bayt MBR, BIOS gerçek mod
; Derle: nasm -f bin boot/boot_v1.asm -o out/novaos-v1.img
; VirtualBox: floppy/HDD olarak tak, EFI kapalı, beklenen: "NovaOS v1 - VirtualBox OK"
[org 0x7c00]
[bits 16]
  cli
  xor ax, ax
  mov ds, ax
  mov es, ax
  mov ss, ax
  mov sp, 0x7c00
  sti
  mov si, msg
print:
  lodsb
  or al, al
  jz done
  mov ah, 0x0e
  mov bh, 0x00
  int 0x10
  jmp print
done:
  hlt
  jmp $
msg: db 'NovaOS v1 - VirtualBox OK', 13, 10, 0
times 510-($-$$) db 0
dw 0xaa55
