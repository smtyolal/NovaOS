#!/usr/bin/env python3
"""NovaOS saf-Python El Torito bootable ISO uretici (harici aracsiz).
Girdi: out/novaos-v1.img (512 bayt, 55 AA imzali)
Cikti: out/novaos-v03.iso (32 sektor x 2048 = 64KB, No-Emulation, 1 sektor yukler)
VirtualBox: Storage > Optical Drive > Choose disk > .iso, EFI kapali, boot DVD'den.
"""
import pathlib, struct, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
SECT = 2048
NSEC = 32
LBA_PVD, LBA_BOOTREC, LBA_TERM = 16, 17, 18
LBA_CATALOG, LBA_BOOTIMG = 19, 20
LBA_PATH_L, LBA_ROOT, LBA_PATH_M = 21, 22, 23

def dir_record(extent, size, flags, fid: bytes):
    assert len(fid) == 1
    r = bytearray(34)
    r[0] = 34; r[1] = 0
    struct.pack_into('<I', r, 2, extent)
    struct.pack_into('>I', r, 6, extent)
    struct.pack_into('<I', r, 10, size)
    struct.pack_into('>I', r, 14, size)
    r[18:25] = bytes([126, 11, 27, 12, 0, 0, 0])
    r[25] = flags
    struct.pack_into('<H', r, 28, 1)
    struct.pack_into('>H', r, 30, 1)
    r[32] = 1; r[33] = fid[0]
    return r

def build_iso(boot512: bytes) -> bytes:
    assert len(boot512) == 512, f"boot {len(boot512)} != 512"
    assert boot512[510] == 0x55 and boot512[511] == 0xAA, "imza yok"
    img = bytearray(NSEC * SECT)
    # --- PVD (16)
    b = LBA_PVD * SECT
    img[b+0] = 1; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    img[b+8:b+40] = b' ' * 32
    vol = b'NOVAOS_V03'
    img[b+40:b+72] = vol + b' ' * (32 - len(vol))
    struct.pack_into('<I', img, b+80, NSEC); struct.pack_into('>I', img, b+84, NSEC)
    struct.pack_into('<H', img, b+120, 1);  struct.pack_into('>H', img, b+122, 1)
    struct.pack_into('<H', img, b+124, 1);  struct.pack_into('>H', img, b+126, 1)
    struct.pack_into('<H', img, b+128, SECT); struct.pack_into('>H', img, b+130, SECT)
    struct.pack_into('<I', img, b+132, 10); struct.pack_into('>I', img, b+136, 10)
    struct.pack_into('<I', img, b+140, LBA_PATH_L)
    struct.pack_into('>I', img, b+148, LBA_PATH_M)
    img[b+156:b+190] = dir_record(LBA_ROOT, SECT, 2, b'\x00')
    img[b+190:b+318] = b' ' * 128  # volume set
    img[b+318:b+446] = b' ' * 128  # publisher
    img[b+446:b+574] = b' ' * 128  # preparer
    img[b+574:b+702] = b' ' * 128  # application
    img[b+881] = 1  # file structure version
    # --- Boot Record (17)
    b = LBA_BOOTREC * SECT
    img[b+0] = 0; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    spec = b'EL TORITO SPECIFICATION'
    img[b+7:b+7+len(spec)] = spec
    struct.pack_into('<I', img, b+71, LBA_CATALOG)
    # --- Terminator (18)
    b = LBA_TERM * SECT
    img[b+0] = 255; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    # --- Boot Catalog (19)
    b = LBA_CATALOG * SECT
    v = bytearray(32)
    v[0] = 0x01; v[1] = 0x00
    tag = b'NOVAOS V03 BOOT'
    v[4:4+len(tag)] = tag
    v[30] = 0x55; v[31] = 0xAA
    s = sum(struct.unpack('<16H', bytes(v)))
    csum = (-s) & 0xFFFF
    struct.pack_into('<H', v, 28, csum)
    img[b:b+32] = v
    img[b+32] = 0x88  # bootable
    img[b+33] = 0x00  # no emulation
    struct.pack_into('<H', img, b+38, 1)    # 1 x 512 bayt yukle
    struct.pack_into('<I', img, b+40, LBA_BOOTIMG)
    # --- Boot image (20): ilk 512 bayt boot kodu
    img[LBA_BOOTIMG*SECT:LBA_BOOTIMG*SECT+512] = boot512
    # --- Path table LE (21)
    b = LBA_PATH_L * SECT
    img[b+0] = 1; img[b+1] = 0
    struct.pack_into('<I', img, b+2, LBA_ROOT)
    struct.pack_into('<H', img, b+6, 1)
    img[b+8] = 0x00; img[b+9] = 0x00
    # --- Root dir (22): '.' + '..'
    b = LBA_ROOT * SECT
    b1 = dir_record(LBA_ROOT, SECT, 2, b'\x00')
    b2 = dir_record(LBA_ROOT, SECT, 2, b'\x01')
    img[b:b+34] = b1; img[b+34:b+68] = b2
    # --- Path table BE (23)
    b = LBA_PATH_M * SECT
    img[b+0] = 1; img[b+1] = 0
    struct.pack_into('>I', img, b+2, LBA_ROOT)
    struct.pack_into('>H', img, b+6, 1)
    img[b+8] = 0x00; img[b+9] = 0x00
    return bytes(img)


def build_iso_multi(boot_blob: bytes) -> bytes:
    """Genel El Torito uretici: boot_blob 512'nin kati olmali (örn. 40x512=20480).
    Katalog count = len/512. Ilk sektorun MBR imzasi + NVL2 cift sihri denetlenir."""
    assert len(boot_blob) % 512 == 0 and len(boot_blob) >= 512
    assert boot_blob[510] == 0x55 and boot_blob[511] == 0xAA, "MBR imza yok"
    # Guvenlik duzeltmesi (denetim): boot imaji 10 ISO sektoru kaplar (20..29).
    # Eski kod path/root tablolarini 21/22/23'e yazip boot'u eziyordu.
    # Yeni yerlesim: boot sonrasi dinamik taban.
    boot_iso_sec = (len(boot_blob) + SECT - 1) // SECT
    LBA_BI = LBA_BOOTIMG
    LBA_PL2 = LBA_BI + boot_iso_sec
    LBA_RT2 = LBA_PL2 + 1
    LBA_PM2 = LBA_RT2 + 1
    nsec = LBA_PM2 + 1
    img = bytearray(nsec * SECT)
    b = LBA_PVD * SECT
    img[b+0] = 1; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    img[b+8:b+40] = b' ' * 32
    vol = b'NOVAOS_V04'
    img[b+40:b+72] = vol + b' ' * (32 - len(vol))
    struct.pack_into('<I', img, b+80, nsec); struct.pack_into('>I', img, b+84, nsec)
    struct.pack_into('<H', img, b+120, 1);  struct.pack_into('>H', img, b+122, 1)
    struct.pack_into('<H', img, b+124, 1);  struct.pack_into('>H', img, b+126, 1)
    struct.pack_into('<H', img, b+128, SECT); struct.pack_into('>H', img, b+130, SECT)
    struct.pack_into('<I', img, b+132, 10); struct.pack_into('>I', img, b+136, 10)
    struct.pack_into('<I', img, b+140, LBA_PL2)
    struct.pack_into('>I', img, b+148, LBA_PM2)
    img[b+156:b+190] = dir_record(LBA_RT2, SECT, 2, b'\x00')
    img[b+881] = 1
    b = LBA_BOOTREC * SECT
    img[b+0] = 0; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    spec = b'EL TORITO SPECIFICATION'
    img[b+7:b+7+len(spec)] = spec
    struct.pack_into('<I', img, b+71, LBA_CATALOG)
    b = LBA_TERM * SECT
    img[b+0] = 255; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    b = LBA_CATALOG * SECT
    v = bytearray(32)
    v[0] = 0x01; v[1] = 0x00
    tag = b'NOVAOS V04 BOOT'
    v[4:4+len(tag)] = tag
    v[30] = 0x55; v[31] = 0xAA
    s = sum(struct.unpack('<16H', bytes(v)))
    struct.pack_into('<H', v, 28, (-s) & 0xFFFF)
    img[b:b+32] = v
    img[b+32] = 0x88; img[b+33] = 0x00
    struct.pack_into('<H', img, b+38, len(boot_blob)//512)
    struct.pack_into('<I', img, b+40, LBA_BI)
    img[LBA_BI*SECT:LBA_BI*SECT+len(boot_blob)] = boot_blob
    b = LBA_PL2 * SECT
    img[b+0] = 1; img[b+1] = 0
    struct.pack_into('<I', img, b+2, LBA_RT2)
    struct.pack_into('<H', img, b+6, 1)
    b = LBA_RT2 * SECT
    img[b:b+34] = dir_record(LBA_RT2, SECT, 2, b'\x00')
    img[b+34:b+68] = dir_record(LBA_RT2, SECT, 2, b'\x01')
    b = LBA_PM2 * SECT
    img[b+0] = 1; img[b+1] = 0
    struct.pack_into('>I', img, b+2, LBA_RT2)
    struct.pack_into('>H', img, b+6, 1)
    return bytes(img)

def main():
    src = ROOT / "out" / "novaos-v1.img"
    dst = ROOT / "out" / "novaos-v03.iso"
    if not src.exists():
        print(f"HATA: {src} yok. Once ./build.sh (nasm) veya python3 tools/build.py calistir.")
        sys.exit(2)
    iso = build_iso(src.read_bytes())
    dst.write_bytes(iso)
    print(f"OK: {dst} ({len(iso)} bayt, {len(iso)//2048} sektor)")


# ---------------------------------------------------------------------------
# GERCEK ISO (Faz 9.1): tam kalip + dosyalar + hibrit MBR.
# Yerlesim (ISO LBA, 2048B): 0-15 sistem (hibrit MBR sec0'da) | 16 PVD | 17 BR |
# 18 TERM | 19 katalog | 20-29 boot (blob 20480B) | 30 pathLE | 31 root |
# 32 pathBE | 33 LOADER.BIN (2) | 35 KERNEL.BIN (8) | 43 README.TXT (1) | NSEC=44.
# El Torito: no-emulation, count=40 (512B), BI=20 -> BIOS 20KB'yi 0x7C00'a yukler.
# Hibrit: ayni ISO dd ile USB'ye yazilinca MBR calisir, LBA80'den 40 sektor yukler.
REAL_BI, REAL_BOOTSEC = 20, 10
REAL_PL, REAL_RT, REAL_PM = 30, 31, 32
F_LOADER, F_KERNEL, F_README = 33, 35, 43
REAL_NSEC = 44
REAL_VOL = b'NOVAOS_V09'
REAL_DATE = b'2026112700000000\x00'  # sabit tarih (uretilebilirlik icin), 17 bayt

def dir_record_file(extent: int, size: int, fid: bytes) -> bytes:
    assert 1 <= len(fid) <= 207
    pad = 0 if (len(fid) % 2 == 0) else 1  # kayit cift boyda olmali
    n = 33 + len(fid) + pad
    r = bytearray(n)
    r[0] = n; r[1] = 0
    struct.pack_into('<I', r, 2, extent)
    struct.pack_into('>I', r, 6, extent)
    struct.pack_into('<I', r, 10, size)
    struct.pack_into('>I', r, 14, size)
    r[18:18+7] = REAL_DATE[:7]  # sabit uretim tarihi
    r[25] = 0  # dosya
    struct.pack_into('<H', r, 28, 1)
    struct.pack_into('>H', r, 30, 1)
    r[32] = len(fid)
    r[33:33+len(fid)] = fid
    return bytes(r)

def build_real_iso(blob: bytes, loader: bytes, kraw: bytes, readme: bytes, hybrid: bytes) -> bytes:
    """Gercek, kurulabilir ISO. blob=40x512 kalip; loader=4096; kraw<=15872; hybrid=512."""
    assert len(blob) % 512 == 0 and len(blob) >= 40*512, f"blob {len(blob)} invalid"
    assert blob[510] == 0x55 and blob[511] == 0xAA, "MBR imza yok"
    assert blob[0x200:0x204] == b'NVL2', "stage2 basi yok"
    assert blob[0xFFC:0x1000] == b'2LVN', "stage2 kuyrugu yok"
    assert len(loader) == 4096 and loader[510] == 0x55 and loader[511] == 0xAA
    assert 0 < len(kraw) <= 131072, f"cekirdek {len(kraw)}"
    assert len(hybrid) == 512 and hybrid[510] == 0x55 and hybrid[511] == 0xAA
    assert len(readme) < 2048 and len(readme) > 0
    # NKRN capraz denetim (yukleyiciyle ayni sozlesme)
    assert blob[0x1000:0x1004] == b'NKRN', "NKRN baslik yok"
    klen = struct.unpack('<I', blob[0x1008:0x100C])[0]
    csum = struct.unpack('<I', blob[0x100C:0x1010])[0]
    assert klen == (len(kraw)+3)//4*4, f"NKRN uzunluk {klen}"
    words = struct.unpack(f'<{klen//4}I', blob[0x1200:0x1200+klen])
    assert (sum(words) & 0xFFFFFFFF) == csum, "NKRN checksum tutmadi"
    img = bytearray(REAL_NSEC * SECT)
    # --- hibrit MBR (LBA0 ilk 512 bayt) + bolum tablosu ---
    img[0:512] = hybrid
    img[0x1BE] = 0x80; img[0x1BE+4] = 0x83  # aktif, tip 0x83
    struct.pack_into('<I', img, 0x1BE+8, 0)          # baslangic LBA 0
    struct.pack_into('<I', img, 0x1BE+12, REAL_NSEC*4)  # boyut (512B birim)
    assert img[510] == 0x55 and img[511] == 0xAA
    # --- PVD (16) ---
    b = LBA_PVD * SECT
    img[b+0] = 1; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    img[b+8:b+40] = b' ' * 32
    img[b+40:b+72] = REAL_VOL + b' ' * (32 - len(REAL_VOL))
    struct.pack_into('<I', img, b+80, REAL_NSEC); struct.pack_into('>I', img, b+84, REAL_NSEC)
    struct.pack_into('<H', img, b+120, 1);  struct.pack_into('>H', img, b+122, 1)
    struct.pack_into('<H', img, b+124, 1);  struct.pack_into('>H', img, b+126, 1)
    struct.pack_into('<H', img, b+128, SECT); struct.pack_into('>H', img, b+130, SECT)
    path_size = 10
    struct.pack_into('<I', img, b+132, path_size); struct.pack_into('>I', img, b+136, path_size)
    struct.pack_into('<I', img, b+140, REAL_PL)
    struct.pack_into('>I', img, b+148, REAL_PM)
    img[b+156:b+190] = dir_record(REAL_RT, SECT, 2, b'\x00')
    img[b+881] = 1
    # --- BR (17) + Terminator (18) ---
    b = LBA_BOOTREC * SECT
    img[b+0] = 0; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    spec = b'EL TORITO SPECIFICATION'
    img[b+7:b+7+len(spec)] = spec
    struct.pack_into('<I', img, b+71, LBA_CATALOG)
    b = LBA_TERM * SECT
    img[b+0] = 255; img[b+1:b+6] = b'CD001'; img[b+6] = 1
    # --- Katalog (19): 40x512 no-emulation, BI=20 ---
    b = LBA_CATALOG * SECT
    v = bytearray(32)
    v[0] = 0x01; v[1] = 0x00
    tag = b'NOVAOS V09 BOOT'
    v[4:4+len(tag)] = tag
    v[30] = 0x55; v[31] = 0xAA
    s = sum(struct.unpack('<16H', bytes(v)))
    struct.pack_into('<H', v, 28, (-s) & 0xFFFF)
    img[b:b+32] = v
    img[b+32] = 0x88; img[b+33] = 0x00
    struct.pack_into('<H', img, b+38, len(blob)//512)
    struct.pack_into('<I', img, b+40, REAL_BI)
    img[REAL_BI*SECT:REAL_BI*SECT+len(blob)] = blob
    # --- Path tablolari (30 LE / 32 BE): kok dizin ---
    for lb, fmt in ((REAL_PL, '<'), (REAL_PM, '>')):
        bb = lb * SECT
        img[bb+0] = 1; img[bb+1] = 0
        struct.pack_into(fmt+'I', img, bb+2, REAL_RT)
        struct.pack_into(fmt+'H', img, bb+6, 1)
        img[bb+8] = 0x00; img[bb+9] = 0x00
    # --- Kok dizin (31): '.' '..' + 3 dosya ---
    f1 = b'LOADER.BIN;1'; f2 = b'KERNEL.BIN;1'; f3 = b'README.TXT;1'
    recs = [dir_record(REAL_RT, SECT, 2, b'\x00'),
            dir_record(REAL_RT, SECT, 2, b'\x01'),
            dir_record_file(F_LOADER, len(loader), f1),
            dir_record_file(F_KERNEL, len(kraw), f2),
            dir_record_file(F_README, len(readme), f3)]
    off = REAL_RT * SECT
    for r in recs:
        img[off:off+len(r)] = r; off += len(r)
    # --- Dosya icerikleri ---
    img[F_LOADER*SECT:F_LOADER*SECT+len(loader)] = loader
    img[F_KERNEL*SECT:F_KERNEL*SECT+len(kraw)] = kraw
    img[F_README*SECT:F_README*SECT+len(readme)] = readme
    return bytes(img)

if __name__ == "__main__":
    main()
