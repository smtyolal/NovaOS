#!/usr/bin/env python3
"""NovaOS Python build orkestratörü. NASM yoksa bile IMG'yi saf Python ile üretir."""
import pathlib, struct, subprocess, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "out"
OUT.mkdir(exist_ok=True)

def build_with_nasm():
    src = ROOT / "boot" / "boot_v1.asm"
    dst = OUT / "novaos-v1.img"
    try:
        subprocess.run(["nasm","-f","bin",str(src),"-o",str(dst)], check=True)
        print(f"nasm ile derlendi: {dst} ({dst.stat().st_size} bayt)")
        return True
    except Exception as e:
        print(f"nasm yok/başarısız ({e}), saf-Python üreticiye geçiliyor...")
        return False

def build_pure_python():
    # boot_v1.asm ile birebir aynı mantık: BIOS teletype ile mesaj yazar.
    # Bkz: index.html içindeki JS üreticiyle aynı baytlar.
    msg = b"NovaOS v1 - VirtualBox OK\r\n\x00"
    code = bytes([
        0xFA,                   # cli
        0x31,0xC0,              # xor ax,ax
        0x8E,0xD8,              # mov ds,ax
        0x8E,0xC0,              # mov es,ax
        0x8E,0xD0,              # mov ss,ax
        0xBC,0x00,0x7C,         # mov sp,0x7C00
        0xFB,                   # sti
        0xBE,0x20,0x7C,         # mov si,0x7C20 (msg adresi)
        0xAC,                   # lodsb
        0x08,0xC0,              # or al,al
        0x74,0x08,              # jz done
        0xB4,0x0E,              # mov ah,0x0E
        0xB7,0x00,              # mov bh,0
        0xCD,0x10,              # int 0x10
        0xEB,0xF3,              # jmp lodsb
        0xF4,                   # hlt
        0xEB,0xFD,              # jmp $
    ])
    assert len(code)==32, len(code)
    img = bytearray(512)
    img[0:len(code)] = code
    img[len(code):len(code)+len(msg)] = msg
    img[510]=0x55; img[511]=0xAA
    dst = OUT / "novaos-v1.img"
    dst.write_bytes(bytes(img))
    print(f"saf-Python ile üretildi: {dst} (512 bayt)")

if __name__=="__main__":
    ok = build_with_nasm()
    if not ok:
        build_pure_python()
