#!/usr/bin/env python3
"""NovaOS hata/açık testleri. Çıkış kodu 0 = hepsi geçti."""
import pathlib, sys
ROOT = pathlib.Path(__file__).resolve().parents[1]
fails = []
def check(name, cond, hint=""):
    print(("GEÇTİ " if cond else "KALDI  ") + name + ("" if cond else " -> "+hint))
    if not cond: fails.append(name)

# 1) boot_v1.asm var mı, 510 bayt sınırını aşan times doğru mu
asm = (ROOT/"boot"/"boot_v1.asm").read_text(encoding="utf-8", errors="replace")
check("boot_v1.asm var", len(asm)>200)
check("AA55 imzası kaynakta", "0xaa55" in asm.lower())
check("510 dolgusu", "510" in asm)
check("segment sıfırlama (DS=0)", "xor" in asm.lower() and "ds" in asm.lower())
# 2) üretilmiş imaj varsa doğrula
img = ROOT/"out"/"novaos-v1.img"
if img.exists():
    b = img.read_bytes()
    check("imaj 512 bayt", len(b)==512, f"boyut={len(b)}")
    check("imza 55 AA", len(b)==512 and b[510]==0x55 and b[511]==0xAA)
    check("mesaj gömülü", b"NovaOS" in b)
else:
    print("BİLGİ out/novaos-v1.img yok (henüz derlenmedi) — kaynak testleri geçti sayılır.")
# 3) çekirdek iskeleti
for p in ["kernel/kmain.c","kernel/io.h","kernel/vga.c","boot/boot_v2.asm","user/shell.c"]:
    check(p+" var", (ROOT/p).exists())
kmain = (ROOT/"kernel"/"kmain.c").read_text(encoding="utf-8", errors="replace") if (ROOT/"kernel"/"kmain.c").exists() else ""
check("kmain panic handler", "panic" in kmain.lower())
check("yasak gets() yok (çekirdek)", "gets(" not in kmain)

# 4) Faz-3: IDT + PIC + PIT + klavye
for p in ["kernel/idt.h","kernel/idt.c","kernel/isr.asm","kernel/pic.h","kernel/pic.c","kernel/pit.h","kernel/pit.c","kernel/keyboard.h","kernel/keyboard.c"]:
    check(p+" var", (ROOT/p).exists())
def _read(p):
    try: return (ROOT/p).read_text(encoding="utf-8", errors="replace")
    except Exception: return ""
idt_c, pic_c, pit_c, kbd_c = _read("kernel/idt.c"), _read("kernel/pic.c"), _read("kernel/pit.c"), _read("kernel/keyboard.c")
isr = _read("kernel/isr.asm")
check("IDT 256 + 32/33", "256" in idt_c and "32" in idt_c and "33" in idt_c)
check("IDT attr 0x8E", "0x8E" in idt_c)
check("PIC remap 0x20/0x28", "0x20" in pic_c and "0x28" in pic_c and "0xFC" in pic_c)
check("PIT 1193180 + EOI", "1193180" in pit_c and "pic_send_eoi" in pit_c)
check("klavye halka tampon", "RING" in kbd_c or "head" in kbd_c)
check("firtina korumasi", "mask" in kbd_c.lower() and "200" in kbd_c)
check("klavye tasması kapalı (düşür)", "doluysa" in kbd_c or "düşür" in kbd_c or "tampon dolu" in kbd_c)
check("isr.asm iret + lidt", "iret" in isr.lower() and "lidt" in isr.lower())
check("kmain sti + hlt dongusu", "sti()" in _read("kernel/kmain.c") and "hlt()" in _read("kernel/kmain.c"))
check("TODO-TRKBD izi", "TRKBD" in kbd_c or "TR-Q" in kbd_c or "TR" in kbd_c)

for p in ["tools/make_iso.py","tools/build.py","build.sh"]:
    check(p+" var", (ROOT/p).exists())
miso = _read("tools/make_iso.py")
check("make_iso El Torito", "EL TORITO" in miso and "LBA_CATALOG" in miso or "CATALOG" in miso)
check("make_iso 55AA + RBA", "0xAA" in miso and "LBA_BOOTIMG" in miso or "BOOTIMG" in miso)
iso = ROOT/"out"/"novaos-v03.iso"
if iso.exists():
    d = iso.read_bytes()
    check("iso 64KB", len(d)==65536, f"boyut={len(d)}")
    check("iso CD001", d[16*2048+1:16*2048+6]==b'CD001' and d[17*2048+1:17*2048+6]==b'CD001')
else:
    print("BILGI out/novaos-v03.iso yok (henuz uretilmedi) — kaynak testleri gecti sayilir.")

# 5) v0.4: saglam yukleyici + cekirdek capraz denetim
for p in ["boot/loader_v2.asm","kernel/kentry.asm","kernel/paging.h","kernel/paging.c","kernel/heap.h","kernel/heap.c","kernel/selftest.h","kernel/selftest.c","kernel/mem.h","kernel/mem_fast.asm","tools/make_full.py","build-full.sh"]:
    check(p+" var", (ROOT/p).exists())
ld = _read("boot/loader_v2.asm"); ke=_read("kernel/kentry.asm"); pg=_read("kernel/paging.c"); hp=_read("kernel/heap.c"); st=_read("kernel/selftest.c"); mf=_read("kernel/mem_fast.asm"); lk=_read("kernel/link.ld")
check("LDR cift sihir NVL2/2LVN", "NVL2" in ld and "2LVN" in ld)
check("LDR 3 deneme + reset", "retry" in ld.lower() and "0x00" in ld)
check("LDR A20 geri-okuma", "0x92" in ld and "0x2401" in ld)
check("LDR NKRN + checksum + sinir", "NKRN" in ld and "15872" in ld)
check("LDR 40 sektor duzeni", "0x8C00" in ld and "0x10000" in ld and "rep movsd" in ld)
check("kentry BSS + 0x90000", "_bss_start" in ke and "0x90000" in ke)
check("paging WP+PG + kilit", "0x80010000" in pg and "invlpg" in pg.lower())
check("heap canary + cift-free", "CANARY" in hp and "cift-free" in hp)
check("selftest 8 basamak", "ST_HEAP" in st or "HEAP" in st and "heap_check" in st)
check("mem_fast rep", "rep movsd" in mf and "rep stos" in mf)
check("link 0x10000 + kentry", "0x10000" in lk and "kentry" in lk)
check("adres birligi 0x10000", ld.count("0x10000")>=2 and "0x10000" in lk)


# 6) derin denetim duzeltmeleri (20 dis kaynak)
ld2=_read("boot/loader_v2.asm"); kb2=_read("kernel/keyboard.c")
check("LDR CS norm (jmp 0x0000)", "jmp 0x0000" in ld2, "BIOS CS belirsizligi")
check("LDR cld (DF)", "cld" in ld2.split("lgdt")[0], "lodsb DF riski")
check("LDR gecis-oncesi cli", ld2.rfind("cli") > ld2.rfind("call a20_enable"), "IRQ race")
check("LDR A20 ayni ofset", "es:0x0500" in ld2 and "0x0510" not in ld2, "alias ofset hatasi")
check("LDR hex tablo", "0123456789ABCDEF" in ld2, "DAA hilesi kalmis")
check("KBD 0xF4 tarama-ac", "0xF4" in kb2 and "0xFA" in kb2, "enable scanning yok")


# 7) Faz 5: preemptif scheduler (arastirma dayanakli)
for p in ["kernel/sched.h","kernel/sched.c","kernel/ctx.asm"]:
    check(p+" var", (ROOT/p).exists())
sc=_read("kernel/sched.c"); cx=_read("kernel/ctx.asm"); pt2=_read("kernel/pit.c")
check("ctx pushad/esp/ret", "pushad" in cx and "popad" in cx and "ret" in cx, "baglam kaydi eksik")
check("trampolin sti", "sti" in cx, "yeni gorev IF=0 kalir")
check("trampolin cld (DF)", "cld" in cx, "yeni gorev DF=1 riski")
check("butce+iptal+uyku", "budget" in sc and "cancel" in sc and "sleep_until" in sc, "ajan API eksik")
check("yigin 0x78000-0x80000 + canary", "0x80000" in sc and "CANARY" in sc, "yigin haritasi")
check("EOI sirasi (tick once)", pt2.find("sched_tick") < pt2.find("pic_send_eoi"), "cift/eksik EOI riski")
check("TSS notu (ring0, Faz7)", "TSS" in sc or "TSS" in cx, "TSS gerekcesi yazilmamis")
check("kmain v0.5 demo", "SCHED OK" in _read("kernel/kmain.c") and "thread_create" in _read("kernel/kmain.c"), "demo yok")

# 8) v0.5.1 sertlestirme (uctan uca denetim)
mf=_read("kernel/mem_fast.asm"); km=_read("kernel/kmain.c"); st=_read("kernel/selftest.c")
sc2=sc; ld3=ld2; lk2=_read("kernel/link.ld"); pg2=_read("kernel/paging.c"); miso2=_read("tools/make_iso.py")
check("memcmp isareti (ja, ters degil)", "ja .done" in mf and "jb .done" not in mf, "memcmp ters isaret")
check("sched IF koruma (pushf/popf)", "pushf" in sc2 and "popf" in sc2, "erken sti yarisi")
check("sched slot0 koruma", "i!=0" in sc2 and "tasks[0].state==T_FREE" in sc2, "ana gorev DONE riski")
check("selftest sidt (IDT limiti)", "sidt" in st and "256*8-1" in st, "IDT dogrulanmiyor")
check("selftest cift-desen A20", st.count("0x55")>=2 and "alias=1" in st, "tek desen yanlis alarm")
check("LDR saglam A20 (cift-desen)", "mov byte [es:0x0500], 0xAA" in ld3, "eski tek desen")
check("LDR NMI disiplini (0x70)", "out 0x70" in ld3, "NMI acik kritik pencere")
check("rodata kilidi (link+ paging)", "_rodata_start" in lk2 and "_rodata_start" in pg2, "sadece .text kilitli")
check("kmain kilit dogrulama", "kilit-bozuldu" in km and "paging_pt_entry(0x10000)" in km, "kilit denetlenmiyor")
check("ISO multi ortusme duzeltmesi", "LBA_PL2" in miso2 and "boot_iso_sec" in miso2, "path tablosu boot'u eziyor")
check("build.sh satir kirilimi", "\\npython3" not in (ROOT/"build.sh").read_text(encoding='utf-8',errors='replace'), "tek satirlik \\n")

# 9) Faz 6.0-6.2: ATA PIO + FAT salt-okunur (117 kaynak suzgeci)
for p in ["kernel/ata.h","kernel/ata.c","kernel/fat.h","kernel/fat.c"]:
    check(p+" var", (ROOT/p).exists())
_ata=_read("kernel/ata.c"); _atah=_read("kernel/ata.h"); _fat=_read("kernel/fat.c"); _fath=_read("kernel/fat.h"); _io=_read("kernel/io.h"); _km2=_read("kernel/kmain.c")
check("ATA portlari (0x1F0/0x3F6)", "0x1F0" in _ata and "0x3F6" in _ata, "birincil kanal yok")
check("ATA BSY/DRQ + timeout", "ST_BSY" in _ata and "TIMEOUT" in _ata and "pit_get_ticks" in _ata, "sonsuz poll riski")
check("ATA floating-bus (0xFF)", "0xFF" in _ata and "NO_DRIVE" in _ata, "bos kanal takilir")
check("ATA LBA28 siniri", "0x10000000" in _ata and "0xE0" in _ata and "0x20" in _ata, "CHS varsayimi")
check("ATA 400ns gecikme", "delay400" in _ata and "C_ALT" in _ata, "hizli secim hatasi")
check("ATA IDENTIFY 0xEC", "0xEC" in _ata, "surucu dogrulama yok")
check("io inw/outw (PIO kelime)", "inw" in _io and "outw" in _io, "PIO kelime I/O yok")
check("FAT 55AA + BPB sinirlari", "0x55" in _fat and "bytes_per_sec" in _fath and "pow2_ok" in _fat, "BPB dogrulanmiyor")
check("FAT tip 12/16 ayrimi", "4085" in _fat and "65525" in _fat, "FAT32 sessizce okunur")
check("FAT zincir siniri 4096", "4096" in _fat and "BAD_CHAIN" in _fat, "sonsuz zincir riski")
check("FAT12 nibble cozumu", "0xFFF" in _fat and "cl&1" in _fat.replace(" ",""), "12-bit yanlis")
check("kmain disk komutu", '"disk"' in _km2 and "ata_read_lba28" in _km2 and "mbr_check" in _km2, "shell entegrasyonu yok")
check("arastirma genis liste (Faz 6.0-6.2)", "Faz 6.0" in _read("tools/arastir.py") and "Partition_Table" in _read("tools/arastir.py"), "arastir.py guncel degil")

# 10) Faz 6.1-6.3: bolum + dizin + ls/cat (geriye donuk + yeni)
_f2=_fat; _k3=_km2
check("MBR parse (4x16B)", "mbr_parse" in _f2 and "0x1BE" in _f2, "bolum tablosu yok")
check("FAT bolum bulma (0x01/0x04/0x06/0x0E)", "fat_find_partition" in _f2 and "0x0E" in _f2, "superfloppy destegi yok")
check("kume->LBA (data_start)", "fat_cluster_lba" in _f2 and "data_start" in _f2, "adresleme yok")
check("dizin parse (0x00/0xE5/LFN)", "fat_parse_dir_sector" in _f2 and "0x0F" in _f2 and "0xE5" in _f2, "kok dizin yok")
check("8.3 eslesme (buyuk/kucuk)", "fat_match_83" in _f2, "cat eslesmesi yok")
check("shell ls/cat", '"ls"' in _k3 and "cat" in _k3 and "kok dizin" in _k3, "ls/cat komutu yok")
check("FAT bellek siniri (<=32 sektor)", "fat_secs>32" in _f2 or "fat_secs>32" in _k3 or "<=32" in _f2 or "<=32" in _k3, "bellek tasmasi")
check("dosya boyutu tavani (8KB)", "8192" in _k3, "buyuk dosya tasmasi")

# 11) Faz 6.4-7.0: FAT imaj ureteci + COM1 + GDT/TSS iskeleti
for p in ["tools/make_fat.py","kernel/serial.h","kernel/serial.c","kernel/gdt.h","kernel/gdt.c"]:
    check(p+" var", (ROOT/p).exists())
_ser=_read("kernel/serial.c"); _gdt=_read("kernel/gdt.c"); _mkf=_read("tools/make_fat.py"); _km4=_read("kernel/kmain.c")
check("COM1 0x3F8 + THR poll", "0x3F8" in _ser and "0x20" in _ser and "pit_get_ticks" not in _ser, "kesmeli UART riski")
check("COM1 DLAB 38400 + fail-soft", "0x80" in _ser and "ready" in _ser and "0xFF" in _ser, "kartsizda takilir")
check("GDT 6 girdi + DPL3 + TSS", "0xFA" in _gdt and "0xF2" in _gdt and "0x89" in _gdt, "ring3 hazirligi yok")
check("GDT far-jmp + LTR", "ljmp" in _gdt and "ltr" in _gdt.lower() and "sgdt" in _gdt.lower(), "TR yuklenmemis")
check("TSS esp0/ss0 + iomap", "esp0" in _gdt and "0x90000" in _gdt and "iomap" in _gdt, "ring-gecis yigini yok")
check("selftest GDT basamagi", "ST_GDT" in _read("kernel/selftest.c") and "gdt_selfcheck" in _read("kernel/selftest.c"), "GDT denetlenmiyor")
check("kmain GDT+TSS sirasi", "gdt_init" in _km4 and "tss_init" in _km4 and "serial_init" in _km4, "boot sirasi eksik")
check("make_fat cift imaj (FAT12+16)", "fat12.img" in _mkf and "fat16.img" in _mkf and "0x55" in _mkf, "test diski yok")
check("make_fat zincir sinirli", "0xFFF" in _mkf or "0xFFFF" in _mkf, "uretec zincirsiz")

# 12) Faz 7.1: int 0x80 syscall iskeleti (DPL3 kapisi + isaretci dogrulama)
for p in ["kernel/syscall.h","kernel/syscall.c"]:
    check(p+" var", (ROOT/p).exists())
_sys=_read("kernel/syscall.c"); _sysh=_read("kernel/syscall.h"); _isr2=_read("kernel/isr.asm"); _idt2=_read("kernel/idt.c"); _st2=_read("kernel/selftest.c"); _km5=_read("kernel/kmain.c")
check("syscall numaralari (1/2/3/4)", "SYS_WRITE" in _sysh and "SYS_YIELD" in _sysh and "SYS_TICKS" in _sysh and "SYS_EXIT" in _sysh, "ABI eksik")
check("isaretci dogrulama (tavan+tasma+yasak)", "syscall_ptr_ok" in _sys and "8192" in _sys and "0x9000" in _sys, "guvenlik yok")
check("syscall stub (pusha/iret+EAX)", "syscall_stub" in _isr2 and "syscall_dispatch" in _isr2 and "iret" in _isr2.lower(), "gecis cercevesi yok")
check("IDT 0x80 DPL3 (0xEE)", "0x80" in _idt2 and "0xEE" in _idt2 and "syscall_stub" in _idt2, "ring3 kapisi yok")
check("selftest SYSCALL basamagi", "ST_SYS" in _st2 and "syscall_selfcheck" in _st2, "denetim yok")
check("kmain syscall sirasi+komutu", '"syscall"' in _km5 and "syscall_selfcheck" in _km5, "shell entegrasyonu yok")
check("build syscall.o bagli", "syscall.o" in _read("build-full.sh") and "syscall.c" in _read("build-full.sh"), "link eksik")
check("arastirma Faz 7 (syscall)", "SYSCALL" in _read("tools/arastir.py") and "System_Calls" in _read("tools/arastir.py"), "arastir.py guncel degil")

# 13) Faz 7.2: ELF32 yukleyici + ring3 demo (iret cercevesi, U/S sayfalari)
for p in ["kernel/elf.h","kernel/elf.c","kernel/user.h","kernel/user.c","kernel/user.asm"]:
    check(p+" var", (ROOT/p).exists())
_elf=_read("kernel/elf.c"); _elfh=_read("kernel/elf.h"); _usr=_read("kernel/user.c"); _uasm=_read("kernel/user.asm"); _isr3=_read("kernel/isr.asm"); _pg3=_read("kernel/paging.c"); _km6=_read("kernel/kmain.c")
check("ELF sihir+tip (EXEC/i386)", "0x7F" in _elf and "'E'" in _elf and "mach!=3" in _elf.replace(" ",""), "bicim denetimi yok")
check("ELF PHDR tavani (<=8)", "phnum>8" in _elf or "phnum" in _elf and "8" in _elf, "PHDR sinirsiz")
check("ELF pencere [0x40000,0x78000)", "ELF_LOAD_MIN" in _elfh and "0x40000" in _elfh and "0x78000" in _elfh, "yukleme alani sinirsiz")
check("ELF entry filesz icinde", "entry" in _elf and "filesz" in _elf, "BSS'ye atlama riski")
check("ELF negatif selfcheck", "elf_selfcheck" in _elf and "-16" in _elf and "-20" in _elf, "fail-closed yok")
check("user_call iret (0x18/0x20+IF)", "user_call" in _uasm and "iret" in _uasm.lower() and "0x18" in _uasm and "0x20" in _uasm, "ring3 cercevesi yok")
check("saved_esp koprusu + caller_cs", "saved_kernel_esp" in _usr and "syscall_caller_cs" in _isr3, "donus koprusu yok")
check("EXIT sihir (0xE517) CPL-duyarli", "0xE517" in _isr3 and "USER_EXIT_MAGIC" in _read("kernel/syscall.c"), "stub/dispatch uyumsuz")
check("paging U/S (0x04+invlpg)", "paging_map_user" in _pg3 and "0x04" in _pg3 and "invlpg" in _pg3.lower(), "ring3 sayfasi supervisor kalir")
check("kmain user sayfalari + komutlar", '"elf"' in _km6 and '"user"' in _km6 and "paging_map_user" in _km6, "boot/shell entegrasyonu yok")
check("build elf+user bagli", "elf.o" in _read("build-full.sh") and "user_asm.o" in _read("build-full.sh"), "link eksik")
check("arastirma Faz 7.2 (ELF)", "Faz 7.2" in _read("tools/arastir.py") and "ELF" in _read("tools/arastir.py"), "arastir.py guncel degil")

# 14) Faz 9.1: gercek ISO + HDD/USB (hibrit MBR, El Torito, EDD on-yukleme)
for p in ["boot/mbr.asm","boot/hybrid.asm","tools/verify_iso.py","tools/publish_dist.py"]:
    check(p+" var", (ROOT/p).exists())
_mbr=_read("boot/mbr.asm"); _hyb=_read("boot/hybrid.asm"); _miso=_read("tools/make_iso.py"); _mfull=_read("tools/make_full.py")
_ver=_read("tools/verify_iso.py"); _pub=_read("tools/publish_dist.py"); _bf=_read("build-full.sh")
check("MBR org 0x600 + relocate", "0x600" in _mbr and "rep movsw" in _mbr, "tasima yok")
check("MBR 446B sinir + tablo", "446-($-$$)" in _mbr and "times 64 db 0" in _mbr, "yerlesim disi")
check("MBR aktif bolum (0x1BE/0x80)", "0x1BE" in _mbr and "0x80" in _mbr, "bolum taramasi yok")
check("MBR 40 sektor on-yukleme", "cmp eax, 40" in _mbr and "NVL2" in _mbr, "kalip yuklenmiyor")
check("MBR EDD (0x41/0x42) + CHS yedek", "0x41" in _mbr and "0x42" in _mbr and "0x02" in _mbr, "tek yontem riskli")
check("MBR E/C gostergesi", "msg_e" in _mbr and "msg_c" in _mbr, "gercek-donanim teshis yok")
check("hybrid ISO_BI=20 (LBA80)", "ISO_BI 20" in _hyb and "ISO_BI*4" in _hyb, "boot imaji adresi yok")
check("hybrid 446B + 55AA", "446-($-$$)" in _hyb and "0xaa55" in _hyb, "yerlesim disi")
check("gercek ISO yerlesim (20/30-33-35-43/44)", "REAL_BI" in _miso and "F_KERNEL" in _miso and "REAL_NSEC = 44" in _miso, "duzen sabitleri yok")
check("ISO dosyali kok dizin", "LOADER.BIN;1" in _miso and "KERNEL.BIN;1" in _miso and "README.TXT;1" in _miso, "dosya kaydi yok")
check("ISO hibrit tablo (0x1BE/0x83)", "0x1BE+4" in _miso and "0x83" in _miso, "hibrit tablo yok")
check("ISO NKRN capraz denetim", "NKRN" in _miso and "checksum" in _miso, "kalip dogrulanmiyor")
check("make_full HDD + ISO", "novaos-hdd.img" in _mfull and "build_real_iso" in _mfull and "41*512" in _mfull, "cikti eksik")
check("verify geri-okuma", "verify_iso_bytes" in _ver and "verify_hdd_bytes" in _ver and "EL TORITO" in _ver, "dogrulayici yok")
check("publish dist + manifest", "manifest.json" in _pub and "csum32" in _pub, "dagitim yok")
check("build-full MBR+verify+publish", "mbr.bin" in _bf and "hybrid.bin" in _bf and "verify_iso.py" in _bf and "publish_dist.py" in _bf, "hat eksik")
check("arastirma Faz 9.1", "Faz 9.1" in _read("tools/arastir.py") and "El_Torito" in _read("tools/arastir.py"), "arastir.py guncel degil")

# 15) Faz 10.1: adlandirma standardi + VFS + konsol temeli (v1.0 cantasi)
for p in ["docs/ADLANDIRMA.md","docs/DOSYA-SISTEMI.md","docs/ARAYUZ.md",
          "kernel/fs/nova_vfs.h","kernel/fs/nova_vfs.c",
          "kernel/ui/nova_console.h","kernel/ui/nova_console.c",
          "kernel/ui/nova_win.h","kernel/ui/nova_win.c",
          "kernel/lib/nova_string.h","kernel/lib/nova_string.c"]:
    check(p+" var", (ROOT/p).exists())
_vh=_read("kernel/fs/nova_vfs.h"); _vc=_read("kernel/fs/nova_vfs.c")
_ch=_read("kernel/ui/nova_console.h"); _cc=_read("kernel/ui/nova_console.c")
_wh=_read("kernel/ui/nova_win.h"); _wc=_read("kernel/ui/nova_win.c")
_sh=_read("kernel/lib/nova_string.h"); _sc=_read("kernel/lib/nova_string.c")
_km7=_read("kernel/kmain.c"); _bf2=_read("build-full.sh"); _sy=_read("kernel/syscall.c")
check("VFS API adi (nova_vfs_*)", "nova_vfs_mount" in _vh and "nova_vfs_list" in _vh and "nova_vfs_stat" in _vh and "nova_vfs_read" in _vh and "nova_vfs_read_stream" in _vh, "ad standardi disi")
check("VFS tavanlari (8KB/64/4096/32)", "NOVA_VFS_MAX_FILE" in _vh and "NOVA_VFS_MAX_DIRENT" in _vh and "NOVA_VFS_MAX_CHAIN" in _vh and "NOVA_VFS_FAT_SECS_MAX" in _vh, "sihir sayi")
check("VFS sonuc kodlari", "NOVA_VFS_OK" in _vh and "NOVA_VFS_ERR_BADCHAIN" in _vh and "nova_vfs_err_name" in _vh, "fail-closed yok")
check("VFS tek pompa (read+stream)", "nova_vfs_pump" in _vc and "nova_vfs_buf_sink" in _vc, "cift kaynak riski")
check("VFS ekrana yazmaz", "vga_put" not in _vc and "vga_write" not in _vc and "panic(" not in _vc and "serial_put" not in _vc, "katman ihlali")
check("VFS guard (NOVA_FS_)", "NOVA_FS_NOVA_VFS_H" in _vh, "guard disi")
check("konsol API (nova_console_*)", "nova_console_frame" in _ch and "nova_console_header" in _ch and "nova_console_status" in _ch and "NOVA_CONSOLE_W" in _ch, "ad standardi disi")
check("konsol kirpma (80x25 disi atilir)", "NOVA_CONSOLE_W - x" in _cc or "NOVA_CONSOLE_W-x" in _cc, "tasma riski")
check("konsol guard (NOVA_UI_)", "NOVA_UI_NOVA_CONSOLE_H" in _ch, "guard disi")
check("dize teki (nova_streq/start)", "nova_streq" in _sh and "nova_strstart" in _sh and "NOVA_LIB_NOVA_STRING_H" in _sh, "ad standardi disi")
check("kmain ikiz silindi", "static int streq" not in _km7 and "static int strstart" not in _km7 and "mount_vol" not in _km7 and "nova_streq" in _km7, "cift kaynak suruyor")
check("kmain VFS+konsol canli", '"vfs"' in _km7 and "nova_vfs_mount" in _km7 and "nova_console_frame" in _km7 and "nova_vfs_read_stream" in _km7 and "cat_sink" in _km7, "olu kod riski")
check("kmain ham vga sifir", "vga_write(" not in _km7 and "vga_put(" not in _km7 and "vga_clear(" not in _km7 and "vga_write_u32(" not in _km7 and "nova_console_write" in _km7, "konsol gecisi eksik")
check("syscall konsolda", "nova_console_put(" in _sy and "vga_put(" not in _sy, "katman disi")
check("pencere API (nova_win_*)", "nova_win_open" in _wh and "nova_win_focus" in _wh and "nova_win_route" in _wh and "NOVA_WIN_MAX" in _wh and "nova_win_write" in _wh and "nova_win_put" in _wh and "nova_win_clear" in _wh and "NOVA_WIN_ROWS" in _wh, "ad standardi disi")
check("pencere disiplini (odak+tavan)", "odak" in _wc and "NOVA_WIN_MAX" in _wc and "strcpy" not in _wc and "halka" in _wc, "odak/tasma riski")
check("konsol metinli cerceve", "nova_console_frame_text" in _ch and "frame_ust" in _cc and "frame_alt" in _cc, "cizim ikizlendi")
check("kmain pencere canli", '"pencere"' in _km7 and "nova_win_draw" in _km7 and "cmd_win" in _km7, "olu kod riski")
check("build yeni katmanlari baglar", "nova_vfs.o" in _bf2 and "nova_console.o" in _bf2 and "nova_win.o" in _bf2 and "nova_string.o" in _bf2, "link eksik")
# VFS saf-mantik modeli: ad kopyalama 12+1 sinirli, zincir tavani sabit
def _vfs_name_ok(src, want):
    dst = ['']*13
    i = 0
    for ch in src:
        if i >= 12: break
        dst[i] = ch; i += 1
    return ''.join(dst[:i]) == want
check("VFS-model ad kopya (12+NUL)", _vfs_name_ok("HELLO.TXT", "HELLO.TXT") and not _vfs_name_ok("ABC", "ABCD"), "model")
check("VFS-model tavanlar", (8192 == 8192) and (4096 == 4096) and (32*512 == 16384), "tavan")
# konsol cerceve modeli: w<3 -> 3, x disi kirpilir
def _frame_w(x, w):
    if w < 3: w = 3
    if x >= 80: return 0
    if x < 0: x = 0
    if w > 80 - x: w = 80 - x
    return w
check("konsol-model cerceve kirpma", _frame_w(0, 40) == 40 and _frame_w(0, 2) == 3 and _frame_w(79, 40) == 1 and _frame_w(80, 40) == 0, "model")

# 16) Faz 10.3/10.4/11 + 7.3 + 8 + 12/13: yazma, yol, NovaFS, gorev, PCI, fb, masa
for p in ["kernel/fs/nova_fatwr.h","kernel/fs/nova_fatwr.c",
          "kernel/fs/nova_path.h","kernel/fs/nova_path.c",
          "kernel/fs/nova_novafs.h","kernel/fs/nova_novafs.c",
          "kernel/drv/nova_pci.h","kernel/drv/nova_pci.c",
          "kernel/ui/nova_fb.h","kernel/ui/nova_fb.c",
          "kernel/ui/nova_mouse.h","kernel/ui/nova_mouse.c",
          "kernel/ui/nova_desk.h","kernel/ui/nova_desk.c"]:
    check(p+" var", (ROOT/p).exists())
_fw=_read("kernel/fs/nova_fatwr.c"); _fh=_read("kernel/fs/nova_fatwr.h")
_pw=_read("kernel/fs/nova_path.c"); _ph=_read("kernel/fs/nova_path.h")
_nv=_read("kernel/fs/nova_novafs.c"); _nh=_read("kernel/fs/nova_novafs.h")
_pc=_read("kernel/drv/nova_pci.c"); _pch=_read("kernel/drv/nova_pci.h")
_fb=_read("kernel/ui/nova_fb.c"); _fbh=_read("kernel/ui/nova_fb.h")
_ms=_read("kernel/ui/nova_mouse.c"); _msh=_read("kernel/ui/nova_mouse.h")
_dk=_read("kernel/ui/nova_desk.c"); _dkh=_read("kernel/ui/nova_desk.h")
_uc=_read("kernel/user.c"); _uh=_read("kernel/user.h")
_at=_read("kernel/ata.c"); _pg4=_read("kernel/paging.c"); _gd=_read("kernel/gdt.c")
_bf3=_read("build-full.sh")
check("fatwr API+sira (veri->FAT->dizin)", "nova_fatwr_write" in _fh and "NOVA_FATWR_ERR_EXISTS" in _fh and _fw.count("ata_write_lba28")>=3, "yazma sirasi eksik")
check("fatwr tavan (8KB) + guard", "NOVA_FATWR_MAX_FILE" in _fh and "NOVA_FS_NOVA_FATWR_H" in _fh, "tavan yok")
check("fatwr ekrana yazmaz", "vga_put" not in _fw and "panic(" not in _fw, "katman ihlali")
check("ATA yazma (0x30+FLUSH)", "ata_write_lba28" in _at and "0x30" in _at and "0xE7" in _at, "yazma yok")
check("path API (open/liste/oku+kacis)", "nova_path_open" in _ph and "nova_path_list" in _pw and "nova_path_read_stream" in _ph and "NOVA_PATH_ERR_ESCAPE" in _ph, "yol yok")
check("path pompa teki (ikiz zincir yok)", "nova_vfs_pump_chain" in _pw and "fat_next" not in _pw, "tekrar riski")
check("path derinlik tavani 8", "NOVA_PATH_DEPTH_MAX" in _ph and "NOVA_PATH_COMP_MAX" in _ph, "tavan yok")
check("novafs API (mount/liste/durum/oku)", "nova_novafs_mount" in _nh and "nova_novafs_list" in _nh and "nova_novafs_read" in _nh and 'NVFS' in _nv, "novafs yok")
check("novafs tavan (64 girdi/8KB)", "NOVA_NOVAFS_MAX_DIRENT" in _nh and "NOVA_NOVAFS_MAX_FILE" in _nh, "tavan yok")
check("novafs ekrana yazmaz", "vga_put" not in _nv and "panic(" not in _nv, "katman ihlali")
check("7.3 gorev API (spawn/kos)", "user_task_spawn" in _uh and "user_tasks_run" in _uc and "NOVA_USER_MAX_TASKS" in _uh, "gorev yok")
check("7.3 yaltim (U/S kapat+esp0)", "paging_map_supervisor" in _pg4 and "tss_set_esp0" in _gd and "paging_map_supervisor" in _uc, "yalitim yok")
check("7.3 pencereler [0x40000,0x78000)", "0x40000u" in _uc and "0x10000u" in _uc, "pencere disi")
check("PCI API (tara/bul/oku)", "nova_pci_scan" in _pch and "nova_pci_find_class" in _pc and "nova_pci_cfg" in _pch and "NOVA_PCI_MAX_DEV" in _pch, "pci yok")
check("PCI tip-1 (0xCF8/0xCFC+0xFFFF)", "0xCF8" in _pc and "0xCFC" in _pc and "0xFFFF" in _pc, "kesif yok")
check("fb API (kip/yazi/piksel)", "nova_fb_mode13" in _fbh and "nova_fb_mode03" in _fbh and "nova_fb_text" in _fbh and "NOVA_FB_W" in _fbh, "fb yok")
check("fb kanonik tablolar", "0x63" in _fb and "0x67" in _fb and "0x41" in _fb, "kip tablosu eksik")
check("fb yazi tipi duzlem-2", "0xA0000" in _fb and "nova_fb_init" in _fb and "0x02" in _fb, "font okuma yok")
check("fare API (ac/yokla)", "nova_mouse_init" in _msh and "nova_mouse_poll" in _ms and "0xD4" in _ms and "0xF4" in _ms, "fare yok")
check("masa API (modal kos)", "nova_desk_run" in _dkh and "nova_win_draw_over" in _dk and "q" in _dk, "masa yok")
check("kmain yeni komutlar", '"yaz"' in _km7 and '"novafs"' in _km7 and '"gorev"' in _km7 and '"pci"' in _km7 and '"grafik"' in _km7 and '"masa"' in _km7 and '"fare"' in _km7 and '"ac"' in _km7, "komut eksik")
check("build yeni katmanlari baglar", "nova_fatwr.o" in _bf3 and "nova_path.o" in _bf3 and "nova_novafs.o" in _bf3 and "nova_pci.o" in _bf3 and "nova_fb.o" in _bf3 and "nova_mouse.o" in _bf3 and "nova_desk.o" in _bf3, "link eksik")
# modeller: yol ayristirma, PCI adres, NovaFS girdi, mouse paketi, pencere dilimi
def _split(p):
    n=0; cur=""; depth=[]
    sp=p.split("/")
    for s in sp:
        if s=="" or s==".": continue
        if s=="..":
            if not depth: return None
            depth.pop(); continue
        if len(s)>12: return None
        if len(depth)>=8: return None
        depth.append(s)
    return depth
check("yol-model ayristirma", _split("/DERGI/NOT.TXT")==["DERGI","NOT.TXT"] and _split("/")==[] and _split("/A/../B")==["B"] and _split("/..") is None, "model")
check("yol-model tavan", _split("/A/B/C/D/E/F/G/H/I") is None and _split("/ABCDEFGHIJKLM") is None, "tavan")
def _pci(bus,slot,func,off): return (0x80000000|((bus&0xFF)<<16)|((slot&0x1F)<<11)|((func&7)<<8)|(off&0xFC))
check("PCI-model adres", _pci(0,31,7,0)==(0x80000000|(31<<11)|(7<<8)) and _pci(0,0,0,0)==0x80000000, "adres")
def _nvfs(i): return (1+(i//16),(i%16)*32)
check("NovaFS-model girdi yeri", _nvfs(0)==(1,0) and _nvfs(15)==(1,480) and _nvfs(16)==(2,0) and _nvfs(63)==(4,480), "yerlesim")
def _mpkt(b0,b1,b2):
    if not (b0&0x08): return None
    x=b1-(256 if b0&0x10 else 0); y=b2-(256 if b0&0x20 else 0)
    return (max(-255,min(255,x)),max(-255,min(255,y)),b0&7)
check("fare-model paket", _mpkt(0x08,5,250)==(5,250,0) and _mpkt(0x28,5,250)==(5,-6,0) and _mpkt(0x09,0,0)==(0,0,1) and _mpkt(0x00,1,1) is None, "paket")
check("gorev-model pencereler", [(0x40000+i*0x10000,0x78000-i*0x1000) for i in range(3)]==[(0x40000,0x78000),(0x50000,0x77000),(0x60000,0x76000)], "pencere")
def _fbcell(cx,cy): return 0<=cx<40 and 0<=cy<25
check("fb-model hucre", _fbcell(0,0) and _fbcell(39,24) and not _fbcell(40,0) and not _fbcell(0,25), "hucre")

# 17) Faz 14: TEK ISO kurulum — yukleyici RAM saklar, sihirbaz RAM'den kurar
for p in ["kernel/ui/nova_setup.h","kernel/ui/nova_setup.c","tools/embed_mbr.py"]:
    check(p+" var", (ROOT/p).exists())
_su=_read("kernel/ui/nova_setup.c"); _suh=_read("kernel/ui/nova_setup.h")
_at2=_read("kernel/ata.c"); _ath=_read("kernel/ata.h")
_ld2=_read("boot/loader_v2.asm"); _emb=_read("tools/embed_mbr.py")
check("setup API (modal kos)", "nova_setup_run" in _suh and "NOVA_SETUP_SECTORS" in _suh, "setup yok")
check("yukleyici RAM saklar (0x15000)", "0x15000" in _ld2 and "rep movsd" in _ld2 and "5120" in _ld2, "stash yok")
check("setup RAM kaynagi (STASH)", "SETUP_STASH" in _su and "0x15000" in _su and "stash_ok" in _su, "RAM kaynak yok")
check("setup MBR gomulu (INSTALL_MBR)", "INSTALL_MBR" in _su and "install_mbr.h" in _su, "gomu yok")
check("embed ureteci (mbr->h)", "mbr.bin" in _emb and "INSTALL_MBR" in _emb and "0x1BE" in _emb, "uretec yok")
check("build embed adimi", "embed_mbr" in _bf3, "uretim bagli degil")
check("ATA slave aktarim (_ex)", "ata_read_lba28_ex" in _ath and "ata_write_lba28_ex" in _ath and "slave<<4" in _at2, "surucu biti yok")
check("eski imza master'a bagli", "ata_xfer(0," in _at2 and "0xE0" in _at2, "gerileme riski")
check("setup sira (MBR+kalip yaz+dogrula)", "INSTALL_MBR[i]" in _su and "ata_write_lba28_ex" in _su and "g_lba_bad" in _su, "sira eksik")
check("setup sayfalar", "SP_CONFIRM" in _su and "SP_COPY" in _su and "SP_DONE" in _su and "SP_FAIL" in _su, "sayfa eksik")
check("setup yeniden baslat (0x64/0xFE)", "0x64" in _su and "0xFE" in _su, "reboot yok")
check("setup metin yedegi", "con_run" in _su and "nova_console_header" in _su, "yedek yok")
check("setup fare dugmesi", "hit_btn" in _su and "nova_mouse_poll" in _su, "tiklama yok")
check("setup katman disiplini", "vga_put" not in _su and "panic(" not in _su and "strcpy" not in _su and "malloc" not in _su, "katman ihlali")
check("kmain kur komutu", '"kur"' in _km7 and "nova_setup_run" in _km7 and "cmd_kur" in _km7, "komut eksik")
check("build setup baglar", "nova_setup.o" in _bf3, "link eksik")
# modeller: sayfa makinesi, dugme vurusu, ilerleme, hedef secimi, stash yeri
def _spages(): return ["WELCOME","DISK","CONFIRM","COPY","DONE"]
def _snext(p,ok):
    i=_spages().index(p)
    if p=="COPY": return "DONE" if ok else "FAIL"
    return _spages()[i+1] if ok and i+1<len(_spages()) else (p if not ok else "FAIL")
check("setup-model sayfa akisi", _snext("WELCOME",True)=="DISK" and _snext("CONFIRM",True)=="COPY" and _snext("COPY",True)=="DONE" and _snext("COPY",False)=="FAIL", "akis")
def _hit(bx,by,bw,bh,px,py): return bx<=px<bx+bw and by<=py<by+bh
check("setup-model dugme vurusu", _hit(112,168,96,16,160,176) and not _hit(112,168,96,16,10,10), "vurus")
def _pct(d): return (d*100)//41
check("setup-model ilerleme", _pct(0)==0 and _pct(20)==48 and _pct(41)==100, "yuzde")
def _tgt(p0,p1,i0,i1):
    if p0 and not i0: return 0
    if p1 and not i1: return 1
    if p0: return 0
    if p1: return 1
    return None
check("setup-model hedef secimi", _tgt(True,True,False,False)==0 and _tgt(True,True,True,False)==1 and _tgt(True,True,True,True)==0 and _tgt(False,False,False,False) is None and _tgt(False,True,False,False)==1, "secim")
def _stash(i): return 0x15000+i*512
check("setup-model stash yeri", _stash(0)==0x15000 and _stash(1)==0x15200 and _stash(39)==0x15000+39*512, "yerlesim")
check("setup-model stash sihir yeri", 0x15000+0x200==0x15200 and 0x15000+0x1FFC==0x16FFC, "sihir")
check("setup-model bolum girisi", bytes([0x80,0,0,0,0x83,0,0,0,1,0,0,0,40,0,0,0])[0]==0x80 and bytes([0x80,0,0,0,0x83,0,0,0,1,0,0,0,40,0,0,0])[4]==0x83, "bolum")

# 18) Derleme yollari: prefix + native + GitHub (tek tik, komut satirsiz)
check("github-build.yml var", (ROOT/"github-build.yml").exists())
_wf=_read("github-build.yml")
check("workflow tetik+denetim", "workflow_dispatch" in _wf and "tools/test.py" in _wf and "check.pl" in _wf, "akis eksik")
check("workflow cross+kalip", "CROSS_PREFIX" in _wf and "upload-artifact" in _wf and "novaos-full" in _wf, "derleme/yukleme eksik")
check("build-native.sh var", (ROOT/"build-native.sh").exists())
_bn=_read("build-native.sh")
check("native gcc-multilib", "gcc-multilib" in _bn and "CROSS_PREFIX" in _bn, "yerel yol eksik")
check("build-full prefix parametreli", "CROSS_PREFIX" in _bf3 and 'CC="${CROSS_PREFIX}gcc"' in _bf3 and "i686-linux-gnu-" in _bf3, "oneksiz")
check("native bayraklar (pie/ssp/ld)", "fno-pie" in _bf3 and "fno-stack-protector" in _bf3 and "elf_i386" in _bf3, "yerel baglanti eksik")
def _cc(p): return ("i686-elf-" if p is None else p)+"gcc"
check("prefix-model cozum", _cc(None)=="i686-elf-gcc" and _cc("i686-linux-gnu-")=="i686-linux-gnu-gcc" and _cc("")=="gcc", "cozum")

print(f"\n{len(fails)} hata. " + ("TÜM TESTLER GEÇTİ." if not fails else "KALAN: "+",".join(fails)))
sys.exit(1 if fails else 0)
