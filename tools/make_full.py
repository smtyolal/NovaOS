#!/usr/bin/env python3
"""NovaOS tam kalip paketleyici: loader.bin (4096B) + cekirdek ham -> ciktilar.
Kullanim: build-full.sh calistirir.
Ciktilar (out/):
  novaos-full.img (20480B ham floppy/HDD kalibi -- degisiklik yok, gerileme icin)
  novaos-hdd.img  (41x512: MBR + kalip -- bolumlu disk; dd ile diske/USB'ye yazilir)
  novaos-full.iso  (GERCEK ISO9660: hibrit MBR + El Torito + LOADER/KERNEL/README)
  dist/manifest.json (panel dagitimi icin, publish_dist.py yazar)
Guvenlik: uzunluk/sihir/checksum capraz denetimleri, uymazsa uretimi durdurur.
"""
import pathlib, struct, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from make_iso import build_real_iso
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "out"
LOADER_SEC, KERN_SEC = 8, 136
README_TXT = b"""NovaOS v0.9 - gercek donanim surumu
=================================
Bu DVD/USB NovaOS isletim sistemini baslatir.

USB'ye yazma (Linux): sudo dd if=novaos-full.iso of=/dev/sdX bs=4M status=progress oflag=sync
  (sdX: USB bellek; disk adini `lsblk` ile dogrula, YANLIS DISK VERI KAYBIDIR.)
HDD imaji: novaos-hdd.img ayni sekilde yazilir (MBR + aktif bolum).

Acilis: BIOS'ta Legacy/CSM acik, Secure Boot kapali, EFI kapali olmali.
Beklenen: 'MBR/HYB E OK' -> 'NovaOS LDR v2 OK' -> SELFTEST OK -> KOD KILITLI.
Komutlar: help, ver, disk, ls, cat, vfs, pencere, cerceve, syscall, elf, user, clear.

Not: SATA AHCI-only makinede `disk` komutu 'yok' der (normaldir);
sistem disksiz de acar. COM1 yoksa seri log uretilmez (normaldir).
"""
def fail(m):
    print("HATA: " + m); sys.exit(1)
def main():
    lb = OUT / "loader.bin"; kb = OUT / "kernel_raw.bin"
    mb = OUT / "mbr.bin"; hb = OUT / "hybrid.bin"
    for p in (lb, kb, mb, hb):
        if not p.exists(): fail(f"out/{p.name} yok")
    loader = lb.read_bytes(); kraw = kb.read_bytes()
    mbr = mb.read_bytes(); hybrid = hb.read_bytes()
    if len(loader) != LOADER_SEC*512: fail(f"loader {len(loader)} != 4096")
    if loader[510] != 0x55 or loader[511] != 0xAA: fail("loader MBR imzasi yok")
    if loader[0x200:0x204] != b'NVL2': fail("stage2 bas sihri yok")
    if loader[0xFFC:0x1000] != b'2LVN': fail("stage2 kuyruk sihri yok")
    if len(mbr) != 512 or mbr[510] != 0x55 or mbr[511] != 0xAA: fail("mbr.bin bozuk")
    if len(hybrid) != 512 or hybrid[510] != 0x55 or hybrid[511] != 0xAA: fail("hybrid.bin bozuk")
    if len(kraw) > KERN_SEC*512-512: fail(f"cekirdek {len(kraw)} > 15872")
    klen = (len(kraw)+3)//4*4
    kraw = kraw + b'\x00'*(klen-len(kraw))
    csum = sum(struct.unpack(f'<{klen//4}I', kraw)) & 0xFFFFFFFF
    hdr = bytearray(512)
    hdr[0:4] = b'NKRN'; struct.pack_into('<H', hdr, 4, 4)
    struct.pack_into('<I', hdr, 8, klen); struct.pack_into('<I', hdr, 12, csum)
    blob = loader + bytes(hdr) + kraw
    blob = blob + b'\x00'*((LOADER_SEC+KERN_SEC)*512 - len(blob))
    assert len(blob) == (LOADER_SEC+KERN_SEC)*512
    (OUT/"novaos-full.img").write_bytes(blob)
    # --- HDD imaji: MBR + aktif bolum (tip 0x83, LBA1, 40 sektor) + kalip ---
    hdd = bytearray(mbr)
    hdd[0x1BE] = 0x80; hdd[0x1BE+4] = 0x83
    struct.pack_into('<I', hdd, 0x1BE+8, 1)
    struct.pack_into('<I', hdd, 0x1BE+12, 40)
    assert hdd[510] == 0x55 and hdd[511] == 0xAA
    (OUT/"novaos-hdd.img").write_bytes(bytes(hdd) + blob)
    # --- GERCEK ISO (eski duzen yerine) ---
    (OUT/"novaos-full.iso").write_bytes(build_real_iso(blob, loader, kraw, README_TXT, hybrid))
    print(f"OK: novaos-full.img ({len(blob)}B) + novaos-hdd.img ({41*512}B) + novaos-full.iso ({44*2048}B) csum={csum:#x}")
if __name__ == "__main__":
    main()
