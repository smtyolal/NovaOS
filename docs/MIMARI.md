# NovaOS Mimari (v0.5.1 guncel, denetim sonrasi)

## Bellek haritasi (gercek mod -> korumali)
- 0x7C00 stage1 (512B MBR) | 0x7E00 stage2 (3.5KB, NVL2...2LVN) | 0x8C00 cekirdek basligi (512B NKRN)
- 0x8E00 ham cekirdek kaynagi | 0x10000 bagli cekirdek (ld: ENTRY kentry) | 0x9000 PDE, 0xA000 PT
- Yigin 0x90000 (asagiya buyur), arena heap .bss icinde 64KB
- Toplam yuk: 40 sektor = 20480B (sec0..39). ISO boot imaji 40 sektor (count=40), IMG ham HDD 20KB.
- v0.6.4 duzeltmesi: heap artik BSS degil — 0x20000'de 64KB (ARENA_BASE), FAT tablosu
  0x30000'de 16KB. Cekirdek ham imaji boylece 15872B sinirina sigar (BSS sismesi kapatildi).
  0x20000-0x40000 kimlik-eslemeli + yukleyici/cekirdek/yiginla cakismaz.
- Faz 7.2: ring3 demo araligi — imaj 0x50000 (1 sayfa), kullanici yigini 0x77000-0x78000
  (1 sayfa, U/S=1). Yukleme penceresi [0x40000,0x78000) (heap/fatbuf/yigin disi).
  Selfcheck scratch: 0x60000 (supervisor sayfa, CPL0 kopyalar).

## Yukleyici v2 (hizli + saglam)
- Hizli yol: BIOS 40 sektoru yuklediyse (ISO) disk okuma YOK, sihir+checksum dogrula, devam.
- Disk yolu: LBA dongusu (sec1..39 -> 0x7E00), INT13 AH=08 geometri, sektor basina 3 deneme + reset.
- A20: 0x92 + cift-desen geri-okuma (0x500 vs 0x100500'e zit 0x55/0xAA yaz, esitlik=alias), olmazsa INT15 2401, yine olmazsa DUR.
- NMI: kritik pencerede 0x70/bit7 ile kapat, stage2 girisinde geri ac.
- Kopya: rep movsd (0x8E00->0x10000), hedefte checksum, BSS'i kentry sifirlar, jmp 0x10000.

## Cekirdek v0.4
- paging: kimlik esleme 0-4MB (4KB), CR0 PG+WP; selftestten SONRA kod R/O (W^X-lite). Non-PAE NX yok -> yol haritasi PAE.
- heap: ilk-uyum + bol/birlestir, MAGIC+CANARY, cift-free/tasma -> sayac+panic, free'de AA boyama (memcmp isareti duzeltildi).
- selftest (9 basamak: +IDT sidt): IDT limit/taban, PIC maske, PIT bolucu(11931±), heap dumani, paging, cift-desen A20, stack canary.
- mem_fast: rep movsd/stosd/cmpsb. Ana dongu: yanki + 1sn istatistik + heap/canary/ESP denetimi + hlt.

## Faz 5: scheduler (v0.5.1 sertlestirmeli)
- TCB (8 slot): esp, yigin (0x80000'den asagi 4KB), oncelik, dilim, butce, uyku, iptal.
- ctx.asm: pushad/esp-kaydet/esp-yukle/popad/ret; trampolin cld+sti ile baslar (TSS yok: ring0).
- IF disiplini: tum kuyruk erisimi pushf/cli/popf (cagiranin IF'si korunur; erken sti yarisi kapatildi).
- pick(): butcede slot0 atlanir, READY yoksa calisir gorev/ana gorev dondurulur (DONE'a dusme yok).
- IRQ0: tick -> kbd -> sched_tick -> EOI. Demo: worker (prio1) + ana yankı; stats: work/switch.

## Faz 9.1: gercek ISO + HDD/USB (v0.9, kurulabilir kalip)
- ISO9660 (44 sektor): LBA0-15 sistem (hibrit MBR + bolum tablosu: aktif/0x83/LBA0/176),
  16 PVD (NOVAOS_V09, boyut 44) + 17 BR (El Torito) + 18 Terminator + 19 katalog
  (checksum'li, 0x88 bootable, no-emulation, count=40, BI=20) + 20-29 boot kalibi
  (20KB blob: stage1+stage2+NKRN+cekirdek) + 30 pathLE + 31 kok dizin
  (`.`, `..`, LOADER.BIN;1, KERNEL.BIN;1, README.TXT;1) + 32 pathBE +
  33 LOADER.BIN + 35 KERNEL.BIN + 43 README.TXT. Tarihler sabit (uretilebilirlik).
- HDD (41 sektor): MBR (boot/mbr.asm: relocate, aktif bolum, EDD-once/CHS-yedek ile
  40 sektor on-yukleme, NVL2+55AA dogrulama) + aktif bolum (tip 0x83, LBA1, 40 sektor) + blob.
- DVD boot: BIOS 40 sektorluk boot imajini 0x7C00'a yukler -> stage1 hizli yol (disk okumaz).
  USB boot (hibrit): MBR ISO LBA20 (=512B LBA80)'den 40 sektor yukler -> hizli yol.
  HDD boot: MBR bolum basindan 40 sektor yukler -> hizli yol. Floppy/ham: stage1 CHS (degisiklik yok).
- Ekranda `MBR E OK` (EDD) veya `MBR C OK` (CHS yedegi) gorunur — gercek-donanim teshisi icin.
- Dogrulama: tools/verify_iso.py geri-okur (ureticiden bagimsiz), test.py §14 + panel sentetik testi.
  Dagitim: tools/publish_dist.py ikilileri src/os/dist/'e kopyalar (manifest: boyut+csum32);
  panel Gercek ISO/HDD'yi tarayicida kurar, indirmede dogrular.

## Eski ISO yerlesimi (tarihce: v0.5.1 duzeltmesi, hello + ilk tam kalip)
- Hello ISO: 32 sektor (boot 1x512 @ LBA20, path/root @ 21/22/23) — degisiklik yok.
- Tam ISO: boot 40x512 = 20480B = 10x2048 @ LBA20..29; path/root dinamik tabanda (30/31/32).
  Eski kod 21/22/23'u boot uzerine yaziyordu (boot bozulmasi). make_iso.py + test.py denetler.

## Faz 6.0-6.2: ATA PIO + FAT (v0.6, 117 kaynak)
- ATA: birincil 0x1F0/0x3F6, LBA28, polling (IRQ yok). BSY/DRQ + 100 tick timeout,
  floating-bus 0xFF, 400ns (alt-status x4), IDENTIFY 0xEC, READ 0x20. Hata kodu doner, asla takilmaz.
- MBR: 55AA + 4x16B bolum (tip, LBA). BPB: bps/spc/rsv/fats/root/total/fat_secs aralikli;
  FAT12 (<4085 kume) / FAT16 (<65525), FAT32 UNSUP. Vol LBA'leri hesaplanir (fat/root/data_start).
- FAT: salt-okunur zincir, adim<=4096, kotu kume/son deger ayrimli, LFN yok. Kutuphane saf
  tamponlarla calisir (disk yokken de test edilir).
- Shell: 128B satir tamponu, tasma dusurme, backspace, komutlar help/ver/disk/clear.
  `disk`: ATA varlik -> LBA0 oku -> MBR -> tip0 + FAT parse. build-full.sh ata.o+fat.o baglar.

## Faz 6.1-6.3: bolum + ls/cat (v0.6.1)
- MBR: 4x16B girdi (boot/tip/LBA/boyut), FAT tipi 0x01/0x04/0x06/0x0E; superfloppy
  (bolumsuz, BPB LBA0'da) desteklenir. `fat_find_partition` ilk FAT bolumunu secer.
- Kilit disiplini: bps==512 sart (ATA 512B okur), fat_secs<=32 (16KB statik tampon),
  dosya<=8KB, zincir<=4096, kok dizin<=64 girdi — hepsi fail-closed.
- `ls`: kok dizin sektorlerini okur, LFN/birim etiketi/silinmis atlanir, 8.3 yazilir.
- `cat AD.EXT`: ham 8.3 eslesme (buyuk/kucuk duyarsiz), FAT tablosu okunur, kume->LBA
  ile veri basilır (yazdirilamayan -> '.'), alt dizin Faz 6.5.

## Faz 6.4: test imaji + COM1 (v0.6.4)
- make_fat.py: FAT12 floppy (2880x512 superfloppy, BPB LBA0) + FAT16 HDD (32768x512,
  MBR tip 0x06, BPB LBA1). Ornek dosyalar HELLO.TXT/TEST.TXT/OKU.BEN. Ikinci disk
  olarak takilir (boot diski NovaOS kalir) — `ls`/`cat` gercek diskte kanitlanir.
- COM1: 0x3F8 38400 8N1, THR-bos poll, DLAB bolucu, kesme yok. Kart yoksa fail-soft
  (ready=0, yazma yok). QEMU `-serial file:out/serial.log` ile boot/tick/komut yakalanir.

## Faz 7.2: ELF32 + ring3 demo (CPL0'de kurulu, tek gidis-donus)
- ELF: yalnizca 32-bit LE EXEC i386; EHDR/PHDR aralikli; PT_LOAD filesz<=memsz,
  memsz<=64KB, pencere [0x40000,0x78000), parc coverage cakismaz, entry filesz icinde.
  `elf_build` minimal EXEC kurar, `elf_load` kopyalar + BSS sifirlar, `elf_selfcheck`
  pozitif + 4 negatif (sihir/makine/pencere/entry) kosar — ring3'e GECIS YOK.
- Ring3: `user_call(entry, user_esp)` iret ile iner (SS=0x20, ESP=kullanici,
  EFLAGS IF=1, CS=0x18). Demo kodu SYS_WRITE("RING3 OK") + SYS_EXIT yapar.
  EXIT CPL3'ten gelirse stub 0xE517 sihriyle saved_kernel_esp'e doner.
- Sayfalama: demo sayfalari U/S=1 (`paging_map_user`), cekirdek supervisor kalir.
  Kesinti sirasinda CPU TSS.esp0 (0x90000) yiginina gecer. Sinir: tek demo gorevi,
  ayri adres uzayi YOK (kimlik esleme) — kullanici kodu ham makine kodu oldugu icin
  guvenilmez girdiden ELF YUKLENMEZ (shell `user` sabit yuk calistirir). Faz 7.3/8.

## Faz 7.0: GDT+TSS iskeleti (CPL=0'de hazirlik)
- Cekirdek GDT: null/0x08 kod0/0x10 veri0/0x18 kod3/0x20 veri3/0x28 TSS (6 girdi, limit 47).
  Loader GDT ile ayni taban/limit — far-jmp + segment tazeleme risksiz.
- TSS: esp0=0x90000/ss0=0x10 (ring-gecis yigini), iomap=sizeof (IO yasak), LTR 0x28.
  Selftest: sgdt limit/taban + str==0x28. Ring3/syscall Faz 7.1'de (int 0x80).

## Faz 7.1: int 0x80 syscall iskeleti (CPL=0'de kurulu, ring3'e hazir)
- Kapi: IDT 0x80, attr 0xEE (DPL3) — CPL0'dan da cagrilir, ring3'te de calisir.
  Stub (isr.asm): pusha+segment, C dispatch (num,a,b,c), donus EAX yuvasina, iret.
- ABI: EAX=num, EBX/ECX/EDX=args, donus EAX. 1=write(fd,buf,len, vga+serial),
  2=yield, 3=ticks, 4=exit(iskelet). Bilinmeyen=-2 (INVAL).
- Isaretci disiplini: [0x1000,0x90000), tasma yok, len<=8192, yasak [0x9000,0xB000)
  (PDE/PT sizintisi onlenir). Bozukta -1 (EFAULT), asla panic yok (fail-closed).
- TSS esp0/ss0 (0x90000/0x10) CPL3->0 geciste CPU tarafindan kullanilir — bu yuzden
  TSS Faz 7.0'da kurulmustu. Selftest: dispatch + gercek int 0x80 (ticks+yazma).
  Shell: `syscall` komutu ticks+yazmayi kapidan gecirir. build-full.sh syscall.o baglar.

## Faz 10.1: v1.0 çantası — adlandirma + VFS + konsol (temizlik, çöp yok)
- `docs/ADLANDIRMA.md`: baglayici standart (Ingilizce tanimlayici, snake_case,
  `nova_<alt>_<fiil>` API, `NOVA_<ALT>_<AD>` tavan, guard `NOVA_<YOL>_<DOSYA>_H`).
  Yeni cekirdek kodu yalnizca `kernel/fs|ui|lib/` altina; `kernel/*.c` duz alanina
  dosya YOK. Uyumluluk tablosu: `boot_v2` tarihsel ornek, `user/shell.c` HOST
  benzetimi (hedef kabuk degil), `fat/ata` v1.0'da `kernel/drv/` altina tasinacak.
- `kernel/fs/nova_vfs.*`: `fat+ata` uzerinde ince bagdastirici (mount/liste/bilgi/oku).
  Global tampon YOK (cagiran `secbuf`+FATBUF verir), ekrana yazmaz, panic etmez.
  Tavanlar: dosya 8KB, dizin 64, zincir 4096, FAT <=32 sektor. Kabuk `vfs` komutu
  mount+sayim yapar (Faz 10.2'de `ls/cat` buraya tasinacak, ikiz kod silinecek).
- `kernel/ui/nova_console.*`: `vga_*` uzerinde ince disiplin (baslik/durum/cerceve,
  80x25 kirpmali). Kabuk `cerceve` komutu demo cizer. `ui/` diske dokunmaz.
- `kernel/lib/nova_string.*`: `nova_streq/nova_strstart` tek kaynagi; kmain'deki
  ikizler silindi (cift kaynak = cop). `lib/` kimseyi cagirmaz.
- Boyut disiplini korundu: uc yeni obje `kernel_raw.bin` icinde, sinir 15872B
  (`make_full.py` asimda uretimi durdurur). build-full.sh ucunu da baglar.
- Test: `test.py` §15 + panel canli testi (§10.1: API, tavan, katman, model).
  `check.pl` temiz (yasak/api disi + TODO/FIXME yok).

## Faz 10.2 + 11.1 + 11.2 (v0.9.2 — kabuk VFS'de, konsolda, pencerede)
- VFS akisi: `nova_vfs_read_stream` + ortak `nova_vfs_pump` tek kaynagi;
  `read` de ayni pompayi tampon-sink ile kullanir (zincir yuruyusu ikizlenmez).
  Sink kurali: icinde VFS cagrisi yok (yeniden-giris yasagi).
- Kabuk tasindi: `cmd_disk/ls/cat` artik `fat_*` cagirmaz; `mount_vol` silindi.
  `cat` 512B parcalar halinde `cat_sink` ile basar (8KB tampon yok, BSS sismez;
  `ls`/`vfs` dizin dizileri yiginda). `cat_sink` disiplini SYS_WRITE ile ayni.
- Konsol gecisi: `kmain` + `syscall` icinde ham `vga_*` cagrisi kalmadi; tek
  gercek kaynak `nova_console` (altta `vga.c` degismedi).
- Pencere: `kernel/ui/nova_win.*` (en cok 4 cerceve, tek odak, kirpmali acilis,
  `strcpy`suz baslik kopyalama). Kabuk `pencere` demosu: Tab=odak, q=cikis
  (modal; cikista saniyelik satir kaldigi yerden devam eder).
- build-full.sh dort objeyi baglar (`nova_win.o` eklendi); `test.py` §15
  genisletildi (pompa, akis, ham-vga sifir, pencere API/disiplin, model).

## Faz 11.3 (v0.9.3 — pencerelerde icerik + kaydirma)
- `nova_win`: pencere basina 6x40 halka satir tamponu (`metin` duz + `uzun`
  dizisi); `put` satir doldurur, tasinca `win_newline` kaydirir; geri-al (8/127)
  satir ici siler; denetim-disi bayt `.` olur (kabuk disipliniyle ayni).
  `write` tek cagrida 512 bayt tavanli. `route` artik odakli pencereye isler.
- `nova_console_frame_text`: icerikli cerceve cizici (duz tampon + lens dizisi
  + halka indisleri). Kenarlik/baslik `frame_ust/frame_alt` tek kaynagindan;
  `nova_console_frame` de onu kullanir (cizim ikizlenmedi). Gecersiz boyut
  bos cerceveye duser; gorunur alan (h-2) ile sinirli, en yeniler altta.
- Boyut disiplini: pencere tamponlari ~1KB BSS (`4*6*40+...`); `kernel_raw`
  siniri `make_full.py` tarafindan korunur (asimda uretim durur).
- Kabuk `pencere` demosu tohum icerikle acilir, her tusta yeniden cizer;
  yazi yalnizca odakli pencerede belirir.

## Faz 10.3 + 10.4 + 11 (v1.0 — yazilabilir + yurunebilir dosya sistemi)
- ATA yazma (`ata_write_lba28`, WRITE 0x30 + FLUSH 0xE7): okumayla ayni
  disiplin (BSY/DRQ tavanli, ERR/DF bildirilir). Yalnizca `nova_fatwr` cagirir.
- `nova_fatwr`: kok dizine tek dosya. Sira: veri -> FAT kopyalari -> dizin.
  Ayni ad = EXISTS (uzerine yazma YOK), bos kume/yuva yoksa NOSPACE.
  Kabuk: `yaz AD.EXT metin...`.
- `nova_path`: `open/list/read(_stream)`. Ayristirma diskten ONCE (kacis =
  ERR_ESCAPE, derinlik<=8, bilesen<=12). Dizin okuma `nova_vfs_pump_chain`
  tek kaynagindan (dosya okuma da ayni pompa; zincir mantigi ikizlenmedi).
  Kabuk: `ls YOL`, `cat`/`ac YOL`.
- `nova_novafs`: superblok `NVFS`+ver(1)+adet(<=64); girdi i =
  sektor(taban+1+i/16)+ofset((i%16)*32); veri mutlak LBA kosulari (<=8KB).
  FAT ile yan yana (ayri LBA). Kabuk: `novafs` (LBA 1..64 tarar).
- Pompa degisimi: `nova_vfs_pump` artik `nova_vfs_pump_chain` ustunde ince
  sarmalayici (davranis ayni: erken EOC = BADCHAIN). Sektor butcesi 256
  (bozuk dizin zinciri sinirsiz okuyamaz).

## Faz 7.3 (v1.0 — cok-gorevli ring3, isbirlikci + yalitli)
- Gorev tablosu (`user.c`, en cok 3): kod penceresi 64KB dilim
  (0x40000/0x50000/0x60000) + kullanici yigini (0x78000/0x77000/0x76000,
  1'er sayfa) + gorev-basina cekirdek yigini (1KB BSS). Dilimler + yiginlar
  cakismaz; hepsi [0x40000,0x78000) icinde (ELF penceresi disiplini surer).
- Yalitim: kosan gorevin SADECE kendi sayfalari U/S (kod ilk sayfasi + yigin);
  digerleri `paging_map_supervisor` ile kapatilir. TSS.esp0 o gorevin
  cekirdek yiginina cevrilir (`tss_set_esp0`); donuste 0x90000'e alinir.
- `user_task_spawn(msg9)` ELF kurar (EBX = taban+31 mesaj adresiyle yamali),
  `user_tasks_run()` sirali kosturur (SYS_EXIT ile donus, durum DONE).
  Kabuk: `gorev` (3 gorev: GOREV0/1/2 OK beklenir). Kesmeli ring3 (preemptif)
  v2.0 (ayri adres uzayi + sayfa tablosu degisimi).

## Faz 8 (v1.0 — kurumsal kesif + olgun servisler)
- PCI tarama (`kernel/drv/nova_pci.*`, ADLANDIRMA'da `drv/` acildi): tip-1
  yapilandirma (0xCF8/0xCFC), yalnizca veriyolu 0 (32 yuva x 8 islev <=256
  okuma). vendor 0xFFFF = bos yuva; cok-islevsizde islev 1..7 atlanir.
  `nova_pci_scan` liste + `nova_pci_find_class(0x01,0x01)` IDE bulma.
  Yazma/IRQ YOK (v2.0). Kabuk: `pci`.
- Auth (`services/auth.cpp`): rol matrisi (admin > operator > viewer),
  varsayilan inkar, 5 basarisizda kilit, kilit-acma/deaktivasyon API'si.
- Logger (`services/logger.cpp`): 4096 halka (en eski duser, tasma yok),
  seviye suzgeci (0-3), tick damgali, `latest/countLevel` sorgulari.

## Faz 12 + 13 (v1.0 — grafik + masaustu)
- `nova_fb`: mod 13h (kanonik IBM tablolari: misc 0x63, seq, crtc, gdc, attr)
  + 256-renk palet (CGA + 6x6x6 + gri). Yazi tipi duzlem-2'den calisma aninda
  (BSS 768B; ham imaj sismez) + gecerlilik (`A` dolu, bosluk bos).
  Cizim disi kirpilir; basarisizlikta metin kip bozulmaz. Geri-donus mod 3
  tablolari + 16-renk paletiyle. Kabuk: `grafik` (tusa basinca doner).
- `nova_mouse`: 8042 yardimci-kanal (A8/20/60 + F6/F4, ACK denetimli),
  IRQ12 YOK (yoklama). Paket: eszaman biti + isaret genisletme + kirpma.
  Yoksa -1 (normal: klavye birincil). Kabuk: `fare` (5sn paket sayar).
- `nova_desk`: cubuk (ad+saat+fare) + menu (kabuk/durum/saat/fare) + icerik
  penceresi (`nova_win_draw_over`: temizlemeden cizim) + alt ipucu.
  Secim 1-4/Tab/fare-X, Enter/sol-tik acar, q=cikis. Mini-kabuk 4 komutlu.
  Kabuk: `masa` (modal).

## Faz 14 (v1.0 — TEK ISO kurulum: Windows tarzi sihirbaz)
- Yukleyici `stage2_entry` girisinde 0x7C00'deki 40 sektoru 0x15000'e saklar
  (`rep movsd`, 5120 dword; cekirdek 0x10000'e, yigin 0x90000'e, paging
  tablolari 0x9000/0xA000'e dokunmaz — bolge disiplini korunur).
- `nova_setup`: kaynak = RAM kalip (sihir NVL2/2LVN ile dogrulanir; yoksa
  DUR). Hedef = takili disklerden secim (varsayilan: goruntusuz disk).
- Kopya: LBA0 = gomulu MBR (`install_mbr.h`, `tools/embed_mbr.py` uretimi;
  bolum degerleri make_full.py ile AYNI: aktif 0x80, tip 0x83, LBA1, 40
  sektor) + LBA1..40 = RAM kalibi. Her sektor yaz -> geri-oku-karsilastir;
  ilk hatada DUR (kod + sektor no). Kaynak disk kavrami YOK (kaynak RAM).
- Giris: klavye birincil (Enter=ileri, v=geri, q=cikis); fare varsa sol-tik
  dugmeleri isletir (vurma testi `hit_btn`). Grafik acilmazsa metin kipi
  ayni akis (`con_run`). Bitti: 0x64/0xFE yeniden baslat veya kabuga don.
- ATA `_ex` varyantlari (`ata_read/write_lba28_ex(slave,...)`): surucu biti
  0xE0|(slave<<4); eski imzasiz cagrilar master'a bagli (`ata_xfer(0,...)`),
  okuma/yazma disiplini (BSY/DRQ/ERR/DF/timeout/FLUSH) aynidir. Hedef yazma
  + goruntu kesfi (hedef sayfasi listesi) bu varyantlari kullanir.
  Kabuk: `kur` (modal). Kullanim: docs/VIRTUALBOX.md Yol G.
