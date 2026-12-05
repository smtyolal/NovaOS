#!/usr/bin/env python3
"""NovaOS kurulum MBR gomusu (Faz 14). out/mbr.bin (512B) -> kernel/install_mbr.h.

Neden uretim? Kurulum sihirbazi hedef diskin LBA0'ina GERCEK mbr.bin'i yazar
(tek kaynak disiplini: MBR mantigi yalnizca boot/mbr.asm'de yasar). Hedef
bolum tablosu make_full.py ile AYNI degerlerle yamanir (aktif 0x80, tip 0x83,
baslangic LBA1, 40 sektor); CHS baytlari sifir birakilir (uretimle ayni).
Cikis dosyasi derleme suresince uretilir, depoya girmez (out/ gibi).
"""
import pathlib, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
MBR = ROOT/"out"/"mbr.bin"
OUT = ROOT/"kernel"/"install_mbr.h"
raw = MBR.read_bytes()
assert len(raw) == 512, f"mbr.bin 512 degil: {len(raw)}"
assert raw[510] == 0x55 and raw[511] == 0xAA, "mbr.bin imza yok"
img = bytearray(raw)
# bolum girisi 0: aktif, tip 0x83, LBA1'den 40 sektor (make_full.py ile ayni)
img[0x1BE:0x1BE+16] = bytes([0x80,0,0,0, 0x83,0,0,0, 1,0,0,0, 40,0,0,0])
body = ",\n ".join(", ".join(f"0x{b:02X}" for b in img[i:i+12]) for i in range(0, 512, 12))
hdr = ("/* URETIM DOSYA — elle duzenleme (tools/embed_mbr.py ciktisi). */\n"
       "#ifndef NOVA_INSTALL_MBR_H\n#define NOVA_INSTALL_MBR_H\n"
       "#include <stdint.h>\n"
       "static const uint8_t INSTALL_MBR[512] = {\n " + body + "\n};\n#endif\n")
if OUT.exists() and OUT.read_text(encoding="utf-8") == hdr:
    print("install_mbr.h guncel.")
else:
    OUT.write_text(hdr, encoding="utf-8")
    print("install_mbr.h yazildi (512B).")
