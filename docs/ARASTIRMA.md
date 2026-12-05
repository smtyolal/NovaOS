# Arastirma + Eksiksiz Asama Listesi (v0.4, Faz 1-5 cekirdek altyapisi)

## Kullanilan dis kaynaklar
- OSDev Wiki "X86 Paging" (8.11.2026 cekildi, scratch/research/paging-ozet.txt): PDE/PTE bitleri
  (P,R/W,U/S,PWT,PCD,A,D,PS,G,PAT), 4K hizalama zorunlulugu, WP biti (CR0.16) varsayilan KAPALI,
  INVLPG gerekliligi (A/D bitlerini 1->0 cevirirken TLB gecersizleme), rezerve bitler 0 olmali,
  higher-half ornegi (0x100000 -> 0xC0000000, PDE#768), 64-bit kanonik adres kurali, NXE/XD.
- OSDev Wiki "X86 Interrupts" (interrupts-ozet.txt): istisna(0-31 Intel'e ayrili) / IRQ / yazilim
  kesmesi siniflari; PIC kaskad + oncelik sirasi; BIOS varsayilan esleme 08-0Fh/70-77h ISTISNALARLA
  CAKISIR -> remap zorunlu (20h-27h); ayni vektorde farkli tur karistirma; klavye tamponu OKUNMAZSA
  sonraki IRQ gelmez; EOI (20h) master/slave; spurious IRQ7; syscall icin INT (orn. 0x80).
- OSDev Wiki "A20 Line" (a20-ozet.txt): A20 = 21. bit; 8086 wrap uyumlulugu; yontemler: klavye
  denetleyici (8042), hizli A20 (0x92), BIOS INT15 AX=2401; GERI-OKUMA TESTI sart (0x500/0x100500).
- Bilinen standartlar (tasarim dayanagi): Intel SDM Cilt 3 (GDT/IDT/paging/istisna), El Torito
  (no-emulation boot), ISO9660 PVD, Multiboot2 (ileride GRUB uyumu), ELF (cekirdek bicimi),
  ACPI/PCI/USB-HID/ATA-ATAPI/FAT (Faz 6+ suruculer icin), UEFI (uzun vade).

## Bu asamada (Faz 1-5) EKSIKSIZ olmasi gerekenler

### 1) Yukleyici (boot)
- [x] MBR imza 55 AA + 512B siniri (boot_v1) — KABUL: VBox'ta yazi.
- [x] Cok sektorlu yuk (LDR v2, 40 sektor): tek okuma hizli yolu (ISO) + LBA dongusu (disk).
- [x] Geometri sorgusu (INT13 AH=08, yedek 63/18) — sabit CHS varsayma HATA olur.
- [x] Sektor basina sinirli deneme (3) + reset + DUR (sonsuz dongu YOK).
- [x] Butunluk: bas+kuyruk sihir + checksum, kopya SONRASI hedefte tekrar dogrula.
- [ ] GRUB/Multiboot2 destegi (v1.0): bellek haritasi + modul yukleme standardi.

### 2) Islemci modu + A20 + GDT
- [x] A20: 0x92 + geri-okuma + INT15 fallback + DUR (OSDev'in uch yontem + test kurali).
- [x] GDT: null/kod/veri, limit dogru, far-jump ile flush.
- [ ] 64-bit yol haritasi: su anki kimlik-esleme + 0x10000 tabani, long-mode'a tasiyabilir olmali
      (PAE -> PML4, kanonik adresler, NXE). Karar: Faz 7 oncesi 64-bit dallanmasi acilacak.

### 3) Kesmeler (IDT/PIC/PIT/klavye)
- [x] IDT 256 girdi, 0-31 istisna (fault_stub->panic), 32 PIT, 33 klavye; attr 0x8E.
- [x] PIC remap 0x20/0x28 + maske (FC/FF); EOI her IRQ'da (slave dahil cift EOI).
- [x] Spurious IRQ7 ve firtina: maskeleme + sayac (OSDev uyarisi: paylasilan IRQ riski simdilik yok,
      PCI/MSI Faz 8+ konusu).
- [x] Klavye: tampon BOSALT (yapismis BIOS verisi), her IRQ'da 0x60 OKU (okunmazsa IRQ durur),
      halka tampon + tasma-dusur.
- [ ] IDT.istisna govdeleri: su an tek fault_stub; Faz 5'te hata kodlu ayrim (PF/DF/GP) + CR2 kaydi.

### 4) Bellek (paging + heap)
- [x] PDE/PT hizalama (4K), rezerve bitler 0, U/S=0 (supervisor), P=1.
- [x] WP ACILDI (varsayilan kapali oldugunu OSDev soyler; acmazsan R/O ise yaramaz).
- [x] A/D bitlerini 1->0 cevirirken INVLPG (TLB kurali).
- [x] Kod kilidi (W^X-lite) selftestten SONRA (once kilitlersen kendini kilitlersin).
- [x] Heap: MAGIC+CANARY, cift-free sayaci, free'de AA boyama, periyodik heap_check.
- [ ] Page-fault isleyici (Faz 5): CR2 oku, swap/buyutme politikasi; simdiki panic dogru varsayilan.
- [ ] Fiziksel sayfa dagitici (bitmap/buddy, Faz 4.5): su an statik kimlik-esleme yeterli.

### 5) Gozlemlenebilirlik + test disiplini
- [x] Kademeli LDR mesajlari (hangi satirda durdugu belli).
- [x] Selftest 8 basamak + bilgi sizdirmayan panic.
- [x] Uc katman test: sayfa ici canli (23), Python statik (test.py), Perl yasak-fonksiyon.
- [ ] QEMU otomasyonu (v1.0): VBox manuel kanit yeterli ama CI icin `qemu-system-i386 -cdrom`
      + seri port (COM1) log yakalama sart. COM1 Faz 5'te eklenecek.

## Altyapi yaparken dusunulmesi gerekenler (sonrasi icin kritik)

1. **Bellek haritasi bir SÖZLESMEDIR.** 0x7C00/0x7E00/0x8C00/0x10000/0x9000-0xB000/0x90000
   degisirse loader+link.ld+pack+test DORDU ayni anda degismeli. Tek kaynak: MIMARI.md.
2. **ABI'yi simdi sabitle:** 32-bit cdecl, syscall vektoru (0x80), kayit sozlesmesi (eax=numara).
   Faz 7'de degistirmek tum kullanici alanini kirar.
3. **Hata modeli fail-closed:** her yeni alt sistem "basarisiz olursa DUR" varsayilaniyla gelir;
   sessiz devam (ornegin checksum atlama) en buyuk mimari suctur.
4. **Surucu modeli karari Faz 6'dan once:** cekirdek-ici (hizli, riskli) vs kullanici-alani (yavas,
   izole). Oneri: depolama+ag kullanici alanina tasinabilir yazilsin (senkron cagri yerine mesaj).
5. **HAL katmani:** port G/C (inb/outb), VGA, zaman; tasinabilirlik (QEMU/VBox/gercek donanim)
   farklari burada toplanir, cekirdek mantigina sizmaz.
6. **Olculebilirlik:** her fazin KABUL kriteri sayisal (or. "boot <2sn", "heap_check 0",
   "firtina esigi 200/tick"). Kriteri olmayan faz bitmis sayilmaz.
7. **Guvenlik invarianlari listesi** (GUVENLIK.md): WP acik, kod R/O, heap canary saglam,
   IRQ maskeleri beklenen, A20 acik. Selftest bunlari her acilista dogrular.

## Derin denetim bulgulari (20 kaynak tarandi: 17 OSDev + 3 onceki)
Taranan: GDT, Real_Mode, BIOS, Boot_Sequence, 8259_PIC, PIT->Programmable_Interval_Timer,
PS/2_Keyboard, VGA_Hardware, ELF, Memory_management, Protected_Mode, System_Calls, El-Torito,
ISO_9660, Serial_Ports, QEMU, Higher_Half_Kernel (+ onceki Paging/Interrupts/A20).

### Bulunan ve DUZELTILEN gercek hatalar
1. **A20 alias testi ofset hatasi (KRITIK):** 0x500 ile ES:0x0510 karsilastiriliyordu; A20 kapaliyken
   ES:0x0510 = 0x4A0'a sariyordu, test 0x500 yerine 0x4A0'i okuyordu -> A20 kapali da olsa "acik"
   diyebilirdi. Duzeltme: iki gorunumde AYNI ofset (es:0x0500). Test: "0x0510 yok" kontrolu.
2. **DF belirsizligi:** BIOS DF=1 birakabilir; lodsb/rep komutlari ters calisirdi. Duzeltme: giriste cld.
3. **CS belirsizligi:** Bazi BIOS'lar 0x07C0:0x0000 yukler (OSDev Boot_Sequence). Duzeltme:
   giriste `jmp 0x0000:.norm`. (Veri erisimleri DS=0 oldugu icin calisiyordu ama garanti degildi.)
4. **Gecis yarisi:** lgdt/CR0 oncesi IF=1 idi; o anda gelen IRQ garbage IDT'ye duser (triple fault).
   Duzeltme: lgdt oncesi cli (Intel onerisi; NMI notu docs'ta).
5. **DAA hex hilesi:** dogrulugu supheli kisayol; yerine 16 baytlik tablo + xlat (kanitlanabilir).
6. **Klavye tarama varsayimi:** 0xF4 hic gonderilmiyordu; artik ACK'li, zaman asimli enable.

### Dogrulugu KANITLANAN kararlar
- GDT tanimlayicilari (9A/CF, 92/CF) + GDTR limit=23 + null ilk girdi.
- PIC 0x20/0x28 (8'in kati sarti) + maske + cift EOI; slave tam maskeli -> spurious ulasamaz.
- El Torito: katalog RBA/count (512B birimi), 0x88 no-emu, checksum sifir-toplam kurali.
- Syscall yonu: INT 0x80 + ASM sarmalayici + isaretci dogrulama (Faz 7 plani gecerli).
- yuksek-yari cekirdek + fiziksel dagitici (bitmap/buddy) Faz 4.5/5 oncesi sart (Higher_Half, memmgmt).
- COM1 + QEMU -serial CI plani gecerli (Serial_Ports, QEMU sayfalari).

### Bilinen eksikler (duzgun sirayla, bahane degil plan)
- Hata kodlu istisnalar ayristirilmadi (PF/DF/GP hepsi fault_stub; donus denenmedigi icin guvenli).
- NMI: v0.5.1'de kritik pencerede kapatilip stage2'de aciliyor (0x70/bit7). Kalici cozum Faz 7'de NMI stub.
- Toplamsal checksum CRC32 degil (bilincli: 16KB icin yeterli hiz/koruma dengesi; CRC32 v1.0).
- TSS/APIC/PAE-NX yok (tek cekirdekli 32-bit Faz 1-5 kapsami; yol haritasi YAPAYZEKA.md'de).

## Faz 5 arastirmasi (20 Wikipedia + OSDev ozeti)
Dayanaklar: preemption (dis scheduler, en ayricalikli halka), RR (esit dilim+daire),
MLFQ (cok kuyruk; v1.0 hedefi), context switch (durumu kaydet/yukle), TSS (ic-halka
yigin isaretcileri — SADECE ring gecisinde gerekli, Faz 7), spinlock (mesgul bekleme;
tek CPU'da cli/sti yeterli, SMP'de xchg).
Kararlar: oncelik(4)+RR, quantum 8/6/4/2, butce (park, oldurme yok), isbirlikci iptal
(zorla oldurme kaynak sizintisi yapar), uykudan iptalle uyandirma, EOI tick'ten sonra
(kesilen gorev donunce tek EOI). Bilinen sinir: uyanan yuksek oncelik, calisan dilim
bitene kadar bekler (80ms'ye kadar; v0.5.x'te wakeup-preemption).

## v0.5.1 uctan uca denetim (2026-11-27)
Tum kaynaklar satir satir tarandi; statik test + canli model + dis kaynak capraz kontrol.
Duzeltilen 8 kritik + 2 hijyen (build.sh, check.pl genisletme) GUVENLIK.md'de listeli.
Test kapsami: test.py 50+ kontrol (IDT sidt, rodata kilidi, ISO overlap, memcmp isareti dahil),
canli panel 40+ kontrol, Perl yasak-fonksiyon taramasi genisletildi.

## Faz 6 arastirmasi (ATA PIO + FAT + bolum tablosu — 2026-11-27 cekildi)
Kaynaklar: scratch/research-faz6/ (ATA_PIO_Mode.html 125KB, FAT.html 103KB, Partition_Table.html 27KB)
+ arastir.py FAZ_KAYNAKLARI'nda kalanlar (ATAPI, Floppy, ISA_DMA) Faz 6 basinda cekilecek.
- ATA PIO: tum ATA suruculer PIO'yu varsayilan desteklemek ZORUNDA; her bayt CPU IO portundan
  gecer (CPU yogun, boot'ta ideal, multitask'te DMA'ya gec). Portlar: birincil 0x1F0/0x3F6,
  ikincil 0x170/0x376; master/slave, LBA28 (28-bit) + LBA48, IDENTIFY, 400ns gecikme
  (Alternate Status okuma), BSY/DRQ poll + timeout SART (sonsuz dongu YOK — fail-closed),
  IRQ yerine poll boot'ta daha guvenli; yazma oncesi cache-flush.
- FAT: tek bagli küme zinciri; BPB (BIOS Parameter Block) + FAT12/16/32 tablosu + 32B dizin
  girdileri (8.3 + LFN). Faz 6 kapsami: salt-okunur PIO okuma + BPB magic + küme zinciri
  uzunluk siniri + bozuk zincirde DUR (sonsuz takip yok). Yazma Faz 6.5'e birakilir.
- Bolum tablosu: MBR 0x1BE'de 4x16B girdi + 55AA; tip 0x0B/0x0C (FAT32), aktif bayrak, LBA baslangic.
  Faz 6 karari: once bolumsuz ham okuma (Faz 6.0), sonra MBR parse + tek FAT bolumu (Faz 6.1).
