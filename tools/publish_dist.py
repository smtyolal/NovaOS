#!/usr/bin/env python3
"""NovaOS dagitim yayini: build cikti ikili dosyalarini panelin okuyacagi dist/ altina kopyalar.
Kullanim: build-full.sh en sonda calistirir.
Cikti: src/os/dist/{loader.bin,kernel_raw.bin,mbr.bin,hybrid.bin,manifest.json}
Panel (index.html) bu dosyalari fetch ile alip GERCEK ISO/HDD imajini tarayicida kurar.
Guvenlik: manifest boyut+checksum icerir; panel indirmede dogrular (bozuk dagitim inmez).
"""
import json, pathlib, struct, datetime
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "out"
DIST = ROOT / "dist"
FILES = ["loader.bin", "kernel_raw.bin", "mbr.bin", "hybrid.bin"]
def csum32(b: bytes) -> int:
    n = len(b) // 4 * 4
    return sum(struct.unpack(f'<{n//4}I', b[:n])) & 0xFFFFFFFF if n else 0
def main():
    DIST.mkdir(exist_ok=True)
    man = {"version": "0.9", "date": datetime.date.today().isoformat(), "files": {}}
    for name in FILES:
        src = OUT / name
        if not src.exists():
            print(f"HATA: out/{name} yok"); raise SystemExit(1)
        data = src.read_bytes()
        (DIST / name).write_bytes(data)
        man["files"][name] = {"size": len(data), "csum32": csum32(data)}
    (DIST / "manifest.json").write_text(json.dumps(man, indent=1) + "\n")
    print(f"OK: dist/ ({', '.join(FILES)} + manifest.json)")
if __name__ == "__main__":
    main()
