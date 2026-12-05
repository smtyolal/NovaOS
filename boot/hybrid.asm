; NovaOS hibrit MBR -- ISO'nun ilk sektoru (USB'ye dd ile yazinca boot eder)
; ISO LBA20'deki 40 sektorluk kalibi (stage1+stage2+cekirdek) 0x7C00'a on-yukler,
; sihirler dogrulanir, 0x7C00'a atlanir (hizli yol). EDD once, CHS yedek. DL korunur.
; Sabit: ISO_BI = 20 (El Torito boot imaji ISO LBA'si) -> 512B LBA = 20*4 = 80.
; Bolum tablosu (0x1BE, 64 bayt) + 55AA: Python doldurur (mesruiyet + arac tanima icin).
%define ISO_BI 20
%define ISO_BI512 (ISO_BI*4)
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
  mov si, msg_hyb
  call print
  mov dword [partlba], ISO_BI512
  mov dl, [drv]
  mov ah, 0x41
  mov bx, 0x55AA
  int 0x13
  jc .chs
  cmp bx, 0xAA55
  jne .chs
  jmp .edd
.fail:
  mov si, msg_bad
  call print
.halt:
  cli
  hlt
  jmp .halt
.edd:
  mov si, msg_e
  call print
  mov dword [done], 0
.eloop:
  mov eax, [done]
  cmp eax, 40
  jae .verify
  mov ebx, 40
  sub ebx, eax
  cmp ebx, 16
  jbe .ehave
  mov ebx, 16
.ehave:
  mov [ecount], ebx
  mov byte [0x800], 16
  mov byte [0x801], 0
  mov [0x802], bx
  mov eax, [done]
  shl eax, 9
  add eax, 0x7C00
  mov [0x804], ax
  mov word [0x806], 0
  mov eax, [partlba]
  add eax, [done]
  mov [0x808], eax
  mov dword [0x80C], 0
  mov byte [retry], 3
.etry:
  mov dl, [drv]
  mov si, 0x800
  mov ah, 0x42
  int 0x13
  jnc .eadv
  mov dl, [drv]
  mov ah, 0x00
  int 0x13
  dec byte [retry]
  jnz .etry
  mov si, msg_disk
  call print
  jmp .halt
.eadv:
  mov eax, [ecount]
  add [done], eax
  jmp .eloop
.chs:
  mov si, msg_c
  call print
  mov dl, [drv]
  mov ah, 0x08
  xor di, di
  mov es, di
  int 0x13
  jc .geo_def
  and cl, 0x3F
  jnz .geo_ok
.geo_def:
  mov cl, 63
  mov dh, 15
.geo_ok:
  mov [spt], cl
  mov al, dh
  inc al
  mov [heads], al
  mov dword [done], 0
.cloop:
  mov eax, [done]
  cmp eax, 40
  jae .verify
  add eax, [partlba]
  xor edx, edx
  movzx ebx, byte [spt]
  div ebx
  mov esi, eax
  inc edx
  mov [sec], dl
  mov eax, esi
  xor edx, edx
  movzx ebx, byte [heads]
  div ebx
  cmp eax, 1023
  ja .fail
  mov ch, al
  mov cl, [sec]
  mov ebx, eax
  shr ebx, 2
  and bl, 0xC0
  or cl, bl
  mov dh, dl
  movzx eax, byte [spt]
  movzx ebx, byte [sec]
  sub eax, ebx
  inc eax
  mov ebx, 40
  sub ebx, [done]
  cmp eax, ebx
  jbe .chave
  mov eax, ebx
.chave:
  mov [ccount], ax
  mov ebx, [done]
  shl ebx, 9
  add ebx, 0x7C00
  mov byte [retry], 3
.chtry:
  push ebx
  push ecx
  push edx
  mov dl, [drv]
  mov ah, 0x02
  mov al, [ccount]
  xor di, di
  mov es, di
  mov bx, [esp+4]
  int 0x13
  pop edx
  pop ecx
  pop ebx
  jnc .cadv
  mov dl, [drv]
  mov ah, 0x00
  int 0x13
  dec byte [retry]
  jnz .chtry
  mov si, msg_disk
  call print
  jmp .halt
.cadv:
  movzx eax, byte [ccount]
  add [done], eax
  jmp .cloop
.verify:
  cmp word [0x7DFE], 0xAA55
  jne .fail
  cmp dword [0x7E00], 0x324C564E   ; 'NVL2'
  jne .fail
  mov si, msg_ok
  call print
  jmp 0x7C00
print:
  lodsb
  or al, al
  jz .done
  mov ah, 0x0E
  xor bx, bx
  int 0x10
  jmp print
.done:
  ret
msg_hyb db 'HYB ', 0
msg_e db 'E', 0
msg_c db 'C', 0
msg_ok db 'OK', 13, 10, 0
msg_bad db 13, 10, 'BOLUM HATA', 13, 10, 0
msg_disk db 13, 10, 'DISK HATA', 13, 10, 0
drv db 0
retry db 0
spt db 0
heads db 0
sec db 0
ccount dw 0
ecount dd 0
done dd 0
partlba dd 0
times 446-($-$$) db 0
times 64 db 0
dw 0xaa55
