#!/usr/bin/env python3
"""NovaOS arastirma hatti: her faz oncesi kaynaklari cek + ozetle (standart kutuphane).
Kullanim: python3 tools/arastir.py "Faz 6"   (URL listesini FAZ_KAYNAKLARI'ndan alir)
Cikti: scratch/research-FAZ/<ad>.html + ozet txt. Cloudflare 403 verirse 1 kez bekleyip gecer.
"""
import os, sys, time, urllib.request, re, html as H
FAZ_KAYNAKLARI = {
  # Genis süzgeç (2026-11-27): 117 kaynak çekildi (scratch/research-full/URL_LIST.txt).
  # Asagidaki çekirdek listeler tekrarlanabilir Tutarlilik için; tam liste docs/KAYNAKLAR.md'de.
  "Faz 6": ["https://wiki.osdev.org/ATA_PIO_Mode","https://wiki.osdev.org/ATAPI",
    "https://wiki.osdev.org/Floppy_Disk_Controller","https://wiki.osdev.org/ISA_DMA",
    "https://wiki.osdev.org/Partition_Table","https://wiki.osdev.org/FAT",
    "https://wiki.osdev.org/File_Systems","https://wiki.osdev.org/VFS",
    "https://wiki.osdev.org/Hard_Disk_Drive","https://wiki.osdev.org/IDE",
    "https://wiki.osdev.org/PCI_IDE_Controller","https://wiki.osdev.org/AHCI",
    "https://en.wikipedia.org/api/rest_v1/page/summary/File_Allocation_Table",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Master_boot_record",
    "https://en.wikipedia.org/api/rest_v1/page/summary/BIOS_parameter_block"],
  "Faz 6.0": ["https://wiki.osdev.org/ATA_PIO_Mode","https://wiki.osdev.org/PCI_IDE_Controller",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Programmed_input-output"],
  "Faz 6.1": ["https://wiki.osdev.org/Partition_Table","https://wiki.osdev.org/FAT",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Master_boot_record"],
  "Faz 6.2": ["https://wiki.osdev.org/FAT","https://wiki.osdev.org/File_Systems","https://wiki.osdev.org/VFS"],
  "Faz 7": ["https://wiki.osdev.org/TSS","https://wiki.osdev.org/Getting_to_Ring_3",
    "https://wiki.osdev.org/SYSCALL","https://wiki.osdev.org/System_Calls",
    "https://wiki.osdev.org/Interrupts","https://wiki.osdev.org/Page_Fault",
    "https://en.wikipedia.org/api/rest_v1/page/summary/System_call",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Protection_ring"],
  "Faz 7.1": ["https://wiki.osdev.org/System_Calls","https://wiki.osdev.org/SYSCALL",
    "https://wiki.osdev.org/Getting_to_Ring_3","https://wiki.osdev.org/TSS",
    "https://en.wikipedia.org/api/rest_v1/page/summary/System_call"],
  "Faz 7.2": ["https://wiki.osdev.org/ELF","https://wiki.osdev.org/Loading_a_Program",
    "https://wiki.osdev.org/Getting_to_Ring_3","https://wiki.osdev.org/Page_Tables",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Executable_and_Linkable_Format"],
  "Faz 9.1": ["https://wiki.osdev.org/El_Torito","https://wiki.osdev.org/ISO_9660",
    "https://en.wikipedia.org/api/rest_v1/page/summary/El_Torito_(CD-ROM_standard)",
    "https://en.wikipedia.org/api/rest_v1/page/summary/ISO_9660",
    "https://en.wikipedia.org/api/rest_v1/page/summary/BIOS_interrupt_call"],
  "Faz 8": ["https://wiki.osdev.org/PCI","https://wiki.osdev.org/USB",
    "https://wiki.osdev.org/AHCI","https://wiki.osdev.org/Serial_Ports",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Capability-based_security",
    "https://en.wikipedia.org/api/rest_v1/page/summary/Access_control"],
  "genel": ["https://wiki.osdev.org/Memory_Management"],
}
def cek(url, dst):
    try:
        req = urllib.request.Request(url, headers={"User-Agent":"NovaOS-arastirma/1.0"})
        with urllib.request.urlopen(req, timeout=30) as r:
            open(dst,"wb").write(r.read()); return True
    except Exception as e:
        print("  ATLAMA", url, e); return False
def ozetle(src, dst, n=2500):
    t = open(src, encoding="utf-8", errors="replace").read()
    m = re.search(r'id="mw-content-text".*?>(.*?)</div>\s*<div id="(catlinks|printfooter)', t, re.S)
    b = m.group(1) if m else t[:60000]
    b = re.sub(r'<script.*?</script>',' ',b,flags=re.S); b = re.sub(r'<style.*?</style>',' ',b,flags=re.S)
    b = re.sub(r'<(h[1-4])[^>]*>(.*?)</\1', r'\n## \2\n', b)
    b = re.sub(r'<[^>]+>',' ',b); b = re.sub(r'\s+',' ',b)
    sents = re.split(r'(?<=[.!?])\s+', b)
    warn = [s for s in sents if re.search(r'must|never|warning|careful|important|fail|triple|corrupt|reserved|ensure|BSY|DRQ|timeout|poll|bound|limit|overflow', s, re.I)][:15]
    open(dst,"w").write(b[:n]+"\n--- UYARILAR ---\n"+" ".join(warn)[:n])
if __name__ == "__main__":
    faz = sys.argv[1] if len(sys.argv)>1 else "genel"
    out = "scratch/research-"+faz.replace(" ","")
    os.makedirs(out, exist_ok=True)
    for u in FAZ_KAYNAKLARI.get(faz, FAZ_KAYNAKLARI["genel"]):
        fn = out+"/"+re.sub(r'\W+','_',u.split('/')[-1])+".html"
        print("cek:", u); cek(u, fn); time.sleep(2)
        try: ozetle(fn, fn+".txt")
        except Exception as e: print("  ozet hata:", e)
    print("OK:", out)
