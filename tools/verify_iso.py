#!/usr/bin/env python3
"""NovaOS gercek ISO + HDD dogrulayici (geri-okuma: ureticiden bagimsiz parse).
Kullanim: python3 tools/verify_iso.py [iso] [hdd]  (varsayilan: out/novaos-full.iso + out/novaos-hdd.img)
Cikis kodu 0 = hepsi gecti. test.py bunu import eder (verify_iso_bytes / verify_hdd_bytes).
"""
import pathlib, struct, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
SECT = 2048
REAL_BI, REAL_BOOTSEC = 20, 10
REAL_PL, REAL_RT, REAL_PM = 30, 31, 32
F_LOADER, F_KERNEL, F_README = 33, 35, 43
REAL_NSEC = 44

def _cd001(b, off):
    return b[off] == 1 and b[off+1:off+6] == b'CD001'

def verify_iso_bytes(d: bytes):
    f = []
    def check(name, cond, hint=""):
        f.append((name, bool(cond), hint))
    check("boyut 2048'nin kati", len(d) % SECT == 0 and len(d) >= REAL_NSEC*SECT, f"{len(d)}")
    # hibrit MBR
    check("hibrit imza 55 AA", len(d) >= 512 and d[510] == 0x55 and d[511] == 0xAA)
    check("hibrit aktif bolum", d[0x1BE] == 0x80 and d[0x1BE+4] != 0, "tablo")
    hstart, hsize = struct.unpack('<II', d[0x1BE+8:0x1BE+16])
    check("hibrit bolum kapsar", hstart == 0 and hsize*512 >= len(d), f"{hstart}/{hsize}")
    # PVD/BR/TERM
    check("PVD CD001", _cd001(d, 16*SECT))
    nle, nbe = struct.unpack('<I', d[16*SECT+80:16*SECT+84])[0], struct.unpack('>I', d[16*SECT+84:16*SECT+88])[0]
    check("PVD boyut tutarli", nle == nbe == len(d)//SECT, f"{nle}/{nbe}")
    check("PVD kok dizin", struct.unpack('<I', d[16*SECT+156+2:16*SECT+156+6])[0] == REAL_RT)
    check("PVD path LE/BE", struct.unpack('<I', d[16*SECT+140:16*SECT+144])[0] == REAL_PL
          and struct.unpack('>I', d[16*SECT+148:16*SECT+152])[0] == REAL_PM)
    check("BR El Torito", d[17*SECT] == 0 and d[17*SECT+1:17*SECT+6] == b'CD001'
          and b'EL TORITO' in d[17*SECT:17*SECT+64])
    check("BR katalog LBA", struct.unpack('<I', d[17*SECT+71:17*SECT+75])[0] == 19)
    check("Terminator", d[18*SECT] == 255 and d[18*SECT+1:18*SECT+6] == b'CD001')
    # katalog
    cb = 19*SECT
    s = sum(struct.unpack('<16H', d[cb:cb+32]))
    check("katalog checksum", (s & 0xFFFF) == 0)
    check("katalog bootable no-emu", d[cb+32] == 0x88 and d[cb+33] == 0x00)
    cnt = struct.unpack('<H', d[cb+38:cb+40])[0]
    bi = struct.unpack('<I', d[cb+40:cb+44])[0]
    check("katalog count=40 BI=20", cnt == 40 and bi == REAL_BI, f"{cnt}/{bi}")
    # boot imaji = 20KB kalip
    bb = REAL_BI*SECT
    check("boot 55AA", d[bb+510] == 0x55 and d[bb+511] == 0xAA)
    check("boot NVL2/2LVN", d[bb+0x200:bb+0x204] == b'NVL2' and d[bb+0xFFC:bb+0x1000] == b'2LVN')
    check("boot NKRN", d[bb+0x1000:bb+0x1004] == b'NKRN')
    klen = struct.unpack('<I', d[bb+0x1008:bb+0x100C])[0]
    csum = struct.unpack('<I', d[bb+0x100C:bb+0x1010])[0]
    kok = bb+0x1200
    kok_ok = 0 < klen <= 15872 and kok+klen <= len(d)
    check("NKRN uzunluk aralikta", kok_ok, f"{klen}")
    if kok_ok:
        w = struct.unpack(f'<{klen//4}I', d[kok:kok+klen])
        check("NKRN checksum", (sum(w) & 0xFFFFFFFF) == csum)
    else:
        check("NKRN checksum", False, "uzunluk disi")
    # kok dizin kayitlari
    rb = REAL_RT*SECT
    seen = {}
    off = 0
    ok = True
    while off < SECT:
        ln = d[rb+off]
        if ln == 0:
            break
        if off+ln > SECT:
            ok = False; break
        flags = d[rb+off+25]
        flen = d[rb+off+32]
        fid = bytes(d[rb+off+33:rb+off+33+flen])
        ext = struct.unpack('<I', d[rb+off+2:rb+off+6])[0]
        sz = struct.unpack('<I', d[rb+off+10:rb+off+14])[0]
        if ext*SECT+sz > len(d):
            ok = False; break
        seen[fid] = (ext, sz, flags)
        off += ln
    check("kok dizin okunabilir", ok and b'\x00' in seen and b'\x01' in seen)
    for fid, (exp_ext, exp_max) in ((b'LOADER.BIN;1', (F_LOADER, 4096)),
                                    (b'KERNEL.BIN;1', (F_KERNEL, 16384)),
                                    (b'README.TXT;1', (F_README, 2048))):
        e = seen.get(fid)
        check(f"dosya {fid.decode()}", e is not None and e[0] == exp_ext and 0 < e[1] <= exp_max and e[2] == 0,
              f"{e}")
    # LOADER icerigi = loader.bin bicimi
    le, ls, _lf = seen.get(b'LOADER.BIN;1', (0, 0, 1))
    if ls == 4096:
        lo = le*SECT
        check("LOADER.BIN icerik", d[lo+510] == 0x55 and d[lo+511] == 0xAA
              and d[lo+0x200:lo+0x204] == b'NVL2', "sihir")
    # KERNEL icerigi NKRN ile tutarli
    ke, ks, _kf = seen.get(b'KERNEL.BIN;1', (0, 0, 1))
    if 0 < ks <= 15872:
        check("KERNEL.BIN == boot cekirdegi", d[ke*SECT:ke*SECT+ks] == d[kok:kok+ks], "farkli")
    # path tablolari
    for lb, fmt, nm in ((REAL_PL, '<', 'LE'), (REAL_PM, '>', 'BE')):
        pb = lb*SECT
        check(f"path {nm} kok", d[pb] == 1 and d[pb+1] == 0
              and struct.unpack(fmt+'I', d[pb+2:pb+6])[0] == REAL_RT, "girdi")
    return f

def verify_hdd_bytes(d: bytes):
    f = []
    def check(name, cond, hint=""):
        f.append((name, bool(cond), hint))
    check("hdd boyut 41x512", len(d) == 41*512, f"{len(d)}")
    check("MBR imza", len(d) >= 512 and d[510] == 0x55 and d[511] == 0xAA)
    check("aktif bolum tip 0x83", d[0x1BE] == 0x80 and d[0x1BE+4] == 0x83)
    st, sz = struct.unpack('<II', d[0x1BE+8:0x1BE+16])
    check("bolum 1..40", st == 1 and sz == 40, f"{st}/{sz}")
    check("kalip NVL2", d[512+0x200:512+0x204] == b'NVL2')
    check("kalip NKRN", d[512+0x1000:512+0x1004] == b'NKRN')
    return f

def main():
    iso = ROOT / "out" / "novaos-full.iso"
    hdd = ROOT / "out" / "novaos-hdd.img"
    fails = []
    if iso.exists():
        for n, ok, h in verify_iso_bytes(iso.read_bytes()):
            print(("GECTI " if ok else "KALDI  ") + "iso " + n + ("" if ok else " -> " + h))
            if not ok: fails.append("iso:" + n)
    else:
        print("BILGI out/novaos-full.iso yok (henuz uretilmedi)")
    if hdd.exists():
        for n, ok, h in verify_hdd_bytes(hdd.read_bytes()):
            print(("GECTI " if ok else "KALDI  ") + "hdd " + n + ("" if ok else " -> " + h))
            if not ok: fails.append("hdd:" + n)
    else:
        print("BILGI out/novaos-hdd.img yok (henuz uretilmedi)")
    print(f"\n{len(fails)} hata. " + ("TUM GERCEK-KALIP TESTLERI GECTI." if not fails else "KALAN: " + ",".join(fails)))
    sys.exit(1 if fails else 0)

if __name__ == "__main__":
    main()
