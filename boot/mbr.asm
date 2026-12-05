; NovaOS HDD MBR -- gercek diske kurulum icin (kod <= 446 bayt: +64 bayt bolum tablosu +55AA)
; BIOS 0x7C00'a yukler; kod 0x600'e tasinir, AKTIF bolum bulunur,
; bolumdeki 40 sektorluk kalip (stage1+stage2+cekirdek) 0x7C00'a on-yuklenir,
; sihirler dogrulanir, 0x7C00'a atlanir (hizli yol: stage1 disk okumaz). DL korunur.
; Yontem: EDD (INT13 AH=42) once, CHS (AH=02) yedek. Bolum tablosu + imza Python tarafindan
; denetlenir (make_full.py); bu kod yalnizca yukler.
; Arastirma: OSDev El Torito/EDD + Intel EDD spec (paket 16B, sayi<=127; guvenli dilim 16).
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
  mov si, msg_mbr
  call print
  mov si, 0x7BE              ; 0x600 + 0x1BE: bolum tablosu
  mov cx, 4
.find:
  cmp byte [si], 0x80        ; aktif mi?
  je .got
  add si, 16
  loop .find
  mov si, msg_noboot
  call print
  jmp .halt
.got:
  cmp byte [si+4], 0         ; tip bossa atla
  je .fail
  mov eax, [si+8]            ; bolum basi LBA
  test eax, eax
  jz .fail
  mov [partlba], eax
  ; EDD destegi var mi? (AH=41)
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
; ---- EDD ile 40 sektor: partlba+0..39 -> 0x7C00 (16'lik dilimler) ----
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
  mov byte [0x800], 16       ; paket boyu
  mov byte [0x801], 0
  mov [0x802], bx            ; sayi
  mov eax, [done]
  shl eax, 9                 ; hedef = 0x7C00 + done*512
  add eax, 0x7C00
  mov [0x804], ax            ; offset (<64KB, segment 0)
  mov word [0x806], 0
  mov eax, [partlba]
  add eax, [done]
  mov [0x808], eax           ; LBA
  mov dword [0x80C], 0
  mov byte [retry], 3
.etry:
  mov dl, [drv]
  mov si, 0x800
  mov ah, 0x42
  int 0x13
  jnc .eadv
  mov dl, [drv]
  mov ah, 0x00               ; reset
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
; ---- CHS yedegi: geometri sorgulu, iz sinirinda bolunmus okuma ----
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
  mov cl, 63                 ; HDD varsayimi (bolumlu disk)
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
  ; LBA = partlba + done (32-bit) -> C/H/S
  add eax, [partlba]
  xor edx, edx
  movzx ebx, byte [spt]
  div ebx                    ; eax=iz, edx=sektor-1
  mov esi, eax
  inc edx
  mov [sec], dl
  mov eax, esi
  xor edx, edx
  movzx ebx, byte [heads]
  div ebx                    ; eax=silindir, edx=kafa
  cmp eax, 1023
  ja .fail
  mov ch, al
  mov cl, [sec]
  mov ebx, eax
  shr ebx, 2
  and bl, 0xC0
  or cl, bl
  mov dh, dl
  ; iz sonuna kadar: n = min(kalan, spt-sec+1)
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
  add ebx, 0x7C00            ; hedef (BX'e tasinacak)
  mov byte [retry], 3
.chtry:
  push ebx
  push ecx
  push edx
  mov dl, [drv]
  mov ah, 0x02
  mov al, [ccount]
  xor di, di                 ; ES=0
  mov es, di
  mov bx, [esp+4]            ; hedef (pushlanan ebx: edx+ecx altinda)
  int 0x13
  pop edx
  pop ecx
  pop ebx
  jnc .cadv
  mov dl, [drv]
  mov ah, 0x00               ; reset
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
  jmp 0x7C00                 ; CS=0, hizli yol
; ---- yardimcilar ----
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
msg_mbr db 'MBR ', 0
msg_e db 'E', 0
msg_c db 'C', 0
msg_ok db 'OK', 13, 10, 0
msg_noboot db 13, 10, 'BOLUM YOK', 13, 10, 0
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
; 0x1BE..0x1FD: bolum tablosu (64 bayt, Python yazar)
times 64 db 0
dw 0xaa55
