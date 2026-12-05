; NovaOS LDR v2 — saglam + hizli yukleyici (8 sektor = 4096 bayt)
; Duzen: sec0 stage1 (MBR) | sec1-7 stage2 (32-bit) | sec8 baslik | sec9-39 cekirdek
; IMG (20KB ham HDD) ve ISO (El Torito, 40 sektorluk boot imaji) ayni yerlesimi kullanir.
; Hizli yol: BIOS 40 sektoru 0x7C00'a yuklemisse (ISO) disk okuma YOK.
; Floppy/HDD yolu: LBA dongusu + INT13, sektor basina 3 deneme, geometri sorgulu.
; Guvenlik: cift sihir (bas/son), sinir denetimi, A20 geri-okuma testi, hatada dur (fail-closed).
[org 0x7C00]
[bits 16]
stage1:
  jmp 0x0000:.norm     ; CS belirsizligine karsi (bazi BIOS'lar 0x07C0:0x0000 yukler)
.norm:
  cli                  ; NMI disiplini: bkz. ARASTIRMA (Intel onerisi)
  cld                  ; DF belirsiz (lodsb/stosb icin sart)
  xor ax, ax
  mov ds, ax
  mov ss, ax
  mov sp, 0x7C00
  mov [bootdrv], dl
  sti
  mov si, msg_ldr
  call print
  cmp dword [0x7E00], 0x324C564E   ; 'NVL2'
  jne .disk
  cmp dword [0x8BFC], 0x4E564C32   ; '2LVN' kuyruk
  je .verify
.disk:
  call disk_load_all
.verify:
  cmp dword [0x7E00], 0x324C564E
  jne .fail_bad
  cmp dword [0x8BFC], 0x4E564C32
  jne .fail_bad
  mov si, msg_ok
  call print
  call a20_enable
  jc .fail_a20
  mov al, 0x80
  out 0x70, al         ; NMI KAPAT (CMOS idx0 sec, bit7=1); kritik pencere icin
  cli                  ; gecis sirasinda IRQ gelebilir (garbage IDT -> triple fault)
  lgdt [gdt_desc]
  mov eax, cr0
  or eax, 1
  mov cr0, eax
  jmp 0x08:stage2_entry
.fail_bad:
  mov si, msg_bad
  call print
  jmp .halt
.fail_a20:
  mov si, msg_a20
  call print
  jmp .halt
.fail_disk:
  mov si, msg_disk
  call print
  mov al, [diskerr]
  call print_hex8
  jmp .halt
.halt:
  cli
  hlt
  jmp .halt
; ---- yardimcilar ----
print:
  lodsb
  or al, al
  jz .done
  mov ah, 0x0E
  mov bh, 0
  int 0x10
  jmp print
.done:
  ret
print_hex8: ; AL'deki bayti 2 hex basar (tablo: DAA hilesinden saglam)
  push bx
  push ax
  mov bx, hexdig
  mov ah, al
  shr al, 4
  xlat
  mov ah, 0x0E
  mov bh, 0
  int 0x10
  pop ax
  push ax
  and al, 0x0F
  xlat
  mov ah, 0x0E
  mov bh, 0
  int 0x10
  pop ax
  pop bx
  ret
hexdig db '0123456789ABCDEF'
; ---- disk: LBA1..39 -> 0x7E00, geometri sorgulu, sektor basina 3 deneme ----
disk_load_all:
  pushad
  mov dl, [bootdrv]
  mov ah, 0x08
  xor di, di
  mov es, di
  int 0x13
  jc .geo_def
  and cl, 0x3F
  jnz .geo_ok
.geo_def:
  test dl, 0x80
  jnz .is_hdd
  mov cl, 18
  mov dh, 1
  jmp .geo_ok
.is_hdd:
  mov cl, 63
  mov dh, 15
.geo_ok:
  mov [spt], cl
  mov al, dh
  inc al
  mov [heads], al
  mov word [lba], 1
  mov word [dstoff], 0x7E00
.next:
  mov ax, [lba]
  cmp ax, 40
  jae .done
  div byte [spt]        ; AL=bölüm AH=kalan
  mov cl, ah
  inc cl                ; sektör (1 tabanli)
  xor ah, ah
  div byte [heads]      ; AL=silindir AH=kafa
  mov ch, al
  mov dh, ah
  mov dl, [bootdrv]
  mov bx, [dstoff]
  xor ax, ax
  mov es, ax
  mov byte [retry], 3
.try:
  mov ah, 0x02
  mov al, 1
  int 0x13
  jnc .good
  mov [diskerr], ah
  mov ah, 0x00
  int 0x13
  dec byte [retry]
  jnz .try
  popad
  jmp stage1.fail_disk
.good:
  add word [dstoff], 512
  inc word [lba]
  jmp .next
.done:
  popad
  ret
; ---- A20: hizli kapı + geri-okuma, olmazsa BIOS ----
a20_enable:
  in al, 0x92
  or al, 2
  and al, 0xFE
  out 0x92, al
  call .test
  jnc .ok
  mov ax, 0x2401
  int 0x15
  call .test
  jnc .ok
  stc
  ret
.ok:
  clc
  ret
.test: ; CF=0 basarili. Saglam cift-desene: lo/hi'ye zit degerler yaz, esitlik=alias.
  ; Tek desenli test, orijinal bayt 0x55/0xAA ise yanlis alarm verirdi.
  push ds
  push es
  push bx
  xor ax, ax
  mov ds, ax
  mov ax, 0xFFFF
  mov es, ax
  mov bl, [0x0500]       ; lo orijinal
  mov bh, [es:0x0500]    ; hi orijinal
  mov byte [0x0500], 0x55
  mov byte [es:0x0500], 0xAA
  mov al, [0x0500]
  cmp al, [es:0x0500]
  je .off                ; ayni gorunuyorsa alias (tek hucre)
  cmp al, 0x55
  jne .off               ; lo yazdigimiz gibi degilse supheli -> guvensiz say
  mov byte [0x0500], 0xAA
  mov byte [es:0x0500], 0x55
  mov al, [0x0500]
  cmp al, [es:0x0500]
  je .off
  cmp al, 0xAA
  jne .off
  mov [0x0500], bl
  mov [es:0x0500], bh
  pop bx
  pop es
  pop ds
  clc
  ret
.off:
  mov [0x0500], bl
  mov [es:0x0500], bh
  pop bx
  pop es
  pop ds
  stc
  ret
msg_ldr db 'NovaOS LDR v2 ', 0
msg_ok db 'OK', 13, 10, 0
msg_bad db 13, 10, 'BOZUK IMAJ', 13, 10, 0
msg_a20 db 13, 10, 'A20 HATA', 13, 10, 0
msg_disk db 13, 10, 'DISK HATA ', 0
bootdrv db 0
diskerr db 0
spt db 63
heads db 16
lba dw 1
dstoff dw 0x7E00
retry db 3
gdt_start:
  dq 0
  dw 0xFFFF, 0x0000, 0x9A00, 0x00CF
  dw 0xFFFF, 0x0000, 0x9200, 0x00CF
gdt_desc:
  dw gdt_desc - gdt_start - 1
  dd gdt_start
times 510-($-$$) db 0
dw 0xaa55
; ================= sektor 1..7 (0x7E00): 32-bit stage2 =================
[bits 32]
  dd 0x324C564E   ; 'NVL2' bas sihri (0x7E00)
  dw 2            ; surum
  dw 0
  dd 3584         ; stage2 uzunlugu
  dd 0            ; (dolguya hizali baslik)
stage2_entry:     ; = 0x7E10
  mov ax, 0x10
  mov ds, ax
  mov es, ax
  mov ss, ax
  mov esp, 0x90000
  ; Faz 14: kurulum kaynagini sakla — 0x7C00'deki 40 sektorluk kalip
  ; 0x15000'e kopyalanir (cekirdek/yigin/paging disi bolge). Sihirbaz hedef
  ; diske buradan yazar: tek ISO + disksiz kurulum mumkun olur.
  mov esi, 0x7C00
  mov edi, 0x15000
  mov ecx, 5120       ; 40*512/4
  cld
  rep movsd
  ; NMI'yi geri AC (kritik pencere bitti; CMOS idx0 secili tut)
  ; 16-bit port I/O 32-bit modda da gecerli.
  xor al, al
  out 0x70, al
  mov esi, msg32
  call puts32
  ; cekirdek basligi 0x8C00'de mi?
  cmp dword [0x8C00], 0x4E524B4E  ; 'NKRN'
  jne .kfail
  mov eax, [0x8C04]   ; toplam ham uzunluk
  cmp eax, 512
  jb .kfail
  cmp eax, 15872
  ja .kfail
  test eax, 3
  jnz .kfail
  ; hizli kopya 0x8E00 -> 0x10000 (rep movsd)
  mov esi, 0x8E00
  mov edi, 0x10000
  mov ecx, eax
  shr ecx, 2
  cld
  rep movsd
  ; checksum dogrula (hedefte)
  mov esi, 0x10000
  mov ecx, eax
  shr ecx, 2
  xor ebx, ebx
.sum:
  lodsd
  add ebx, eax
  loop .sum
  cmp ebx, [0x8C08]
  jne .kfail
  mov esi, msg32b
  call puts32
  jmp 0x10000     ; kentry
.kfail:
  mov esi, msg32e
  call puts32
.khalt:
  cli
  hlt
  jmp .khalt
; ---- 32-bit VGA metin (ASCII) ----
puts32:
  pushad
  mov edi, [cursor]
.putc:
  lodsb
  test al, al
  jz .done
  cmp al, 10
  je .nl
  mov [0xB8000 + edi*2], al
  mov byte [0xB8001 + edi*2], 0x07
  inc edi
  cmp edi, 2000
  jb .putc
  call scroll32
  mov edi, 1920
  jmp .putc
.nl:
  mov eax, edi
  mov ebx, 80
  xor edx, edx
  div ebx
  inc eax
  mul ebx
  mov edi, eax
  cmp edi, 2000
  jb .putc
  call scroll32
  mov edi, 1920
  jmp .putc
.done:
  mov [cursor], edi
  popad
  ret
scroll32: ; 24 satir yukari (rep movsd: hizli)
  pushad
  mov esi, 0xB80A0
  mov edi, 0xB8000
  mov ecx, 960
  cld
  rep movsd
  mov edi, 0xB8000 + 1920*2
  mov ecx, 80
  mov ax, 0x0720
.clr:
  stosw
  loop .clr
  popad
  ret
msg32 db 'NovaOS v0.4 yukleyici: korumali mod OK', 10, 0
msg32b db 'Cekirdek kopya+checksum OK, atlaniyor...', 10, 0
msg32e db 'CEKIRDEK HATA: sihir/uzunluk/checksum', 10, 0
cursor dd 160
times 4092-($-$$) db 0
dd 0x4E564C32    ; '2LVN' kuyruk sihri (0x8BFC)
