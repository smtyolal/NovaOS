# Güvenlik — Tehdit modeli + Açık Günlüğü (v0.5.1 güncel, uçtan uca denetim)

## Tehdit modeli (v0.1-v0.5)
- Fiziksel erişim VirtualBox'ta bizde; amaç: çökmeye dayanıklılık + kötü girdiye direnç.
- Saldırı yüzeyi: bootloader (bozuk BIOS verisi), klavye (sonsuz kesme), disk (bozuk FAT), shell (taşma).

## Kapatılan açıklar
- [x] MBR imza kontrolü: son 2 bayt 55 AA. test.py + canlı test denetler.
- [x] Boyut taşması: boot_v1 512 baytı geçemez.
- [x] Segment kayması: DS=ES=SS=0, SP=0x7C00 sabitlendi.
- [x] Klavye kesme fırtınası (v0.3): tick başına 200+ kesme gelirse IRQ1 50 tick maskelenir, storm sayacı artar. `kbd_storm_active()` ekrana yazar.
- [x] Klavye tampon taşması (v0.3): 256 bayt halka tampon, dolunca düşür (drop), asla üzerine yazma. `gets/strcpy` yasak (check.pl).
- [x] Boşta ısınma/kilit: ana döngüde `hlt` ile kesme bekleme.
- [x] CPU hatası sessizliği: IDT 0-31 hepsi fault_stub -> `isr_fault` panic'e düşer.

## Sırada
- [x] Ring3 yaltim notu (v0.8): kimlik esleme suruyor; ayri adres uzayi Faz 7.3/8.
- [x] Gorev yalitimi (v1.0, Faz 7.3): kosan gorevin yalnizca kendi sayfalari U/S
  (`paging_map_supervisor` ile digerleri kapatilir) + gorev-basina cekirdek
  yigini (`tss_set_esp0`). Kalan: preemptif ring3 + ayri adres uzayi (v2.0).
- [ ] Gercek donanim matriksi: asagidaki tablo gonullu raporlariyla buyur (Yol E).
- [ ] USB yazma guvenligi: `dd` hedef dogrulama (`lsblk`), Rufus DD modu notu panel rehberinde.
- [x] FAT bozukluğu (v0.6): küme zinciri <=4096 + BPB aralık denetimi + superfloppy/MBR.
- [x] FAT yazma disiplini (v1.0): veri->FAT->dizin sirasi, uzerine-yazma YOK
  (EXISTS), tavan 8KB, tum yazmalar ATA timeout'lu + FLUSH'lu; yarida kesinti
  yetim zincir birakir (v2.0 chkdsk), dizin girdisi atomik gorunur.
- [x] Yol kacisi (v1.0): `..` kokten yukari cikamaz (disk okumadan once
  ERR_ESCAPE), derinlik<=8 + bilesen<=12, dizin sektor butcesi 256.
- [x] PCI salt-okunur (v1.0): yalniz tip-1 okuma (veriyolu 0, <=256 okuma);
  BAR yazma/IRQ baglama YOK (v2.0).
- [x] Syscall isaretci dogrulama (v0.7): tavan 8KB + tasma + yasak [0x9000,0xB000).
- [x] ELF bicim denetimi (v0.8): EXEC/i386, PHDR<=8, pencere [0x40000,0x78000), entry filesz icinde.
- [ ] Ring3 yaltim: kimlik esleme suruyor — kullanici kodu supervisor sayfalari okuyabilir,
  U/S yalnizca demo araliginda acik. Ayri adres uzayi + gorev-basina cekirdek yigini Faz 7.3/8.
- [ ] Çift boot / dd: build.sh onayı (mevcut) + imaj türü denetimi.
- [ ] TR-Q klavye: şu an US + TODO-TRKBD işareti (v0.6).

## Test komutları
```bash
python3 tools/test.py
perl tools/check.pl
```

## v0.4 ek mitigasyonlar
- [x] Yukleyici butunlugu: NVL2/2LVN cift sihir + NKRN checksum (stage1, stage2, pack script uclu denetler).
- [x] Sonsuz dongu yok: INT13 sektor basina 3 deneme + reset, basarisizsa DUR (DoS guvenli).
- [x] W^X-lite: kod sayfalari selftestten sonra R/O, CR0.WP acik (v0.5.1'de .rodata da R/O; kilit her saniye dogrulanir).
- [x] Heap: MAGIC+CANARY, cift-free sayaci, free'de AA boyama (veri sizintisi yok), heap_check her saniye.
- [x] Panic disiplini: kayit dump YOK, sadece kisa kod (bilgi sizdirmaz), hlt ile dur.
- [ ] PAE + NX biti (v1.0), SMAP/SMEP varsa ac (v1.0), disk sifreleme (v2.0).

## v0.5 ek mitigasyonlar
- [x] Acilk (starvation): katmanli oncelik + dilim; dusuk oncelik uykuda beklemez (uyku sayaci ayri).
- [x] Yigin tasmasi: her gorevde CANARY + ESP araligi (selfcheck + saniyelik denetim).
- [x] EOI disiplini: tick EOI'dan once; cift/eksik EOI yok (gerekce sched.c'de).
- [x] Yeniden-giris: paylasilan kuyruk cli/sti altinda (tek CPU); SMP'de spinlock (yol haritasi).

## v0.5.1 denetim bulgulari (8 kritik duzeltme)
- [x] memcmp_fast isaret tersligi: `jb` -> `ja` (C standardina uygun; aksi halde siralama guvenligi bozulurdu).
- [x] Scheduler erken-sti yarisi: tum kritik bolgeler pushf/cli/popf ile IF-korumali; kmain selftest oncesi IRQ giremez.
- [x] Slot0 (ana gorev) DONE olamaz: pick() butcede ana gorevi atlar, fallback her zaman calisir gorev dondurur.
- [x] A20 tek-desen coincidir: cift-desen (0x55/0xAA capraz) + restore; hem loader hem selftest ayni mantik.
- [x] NMI kritik penceresi: lgdt/CR0 oncesi 0x70 ile kapat, stage2'de geri ac (triple-fault disiplini).
- [x] Trampolin DF: `cld` eklendi (yeni gorev DF=1 baslarsa rep komutlari ters calisirdi).
- [x] .rodata R/O: link.ld sembolleri + paging_lock_code() genisletildi + kmain her saniye kilidi dogrular.
- [x] ISO multi overlap: boot 10 ISO sektoru (20..29), path/root dinamik tabana tasindi (LBA_PL2/RT2/PM2); eski kod 21..23'u eziyordu.
- [x] IDT dogrulama: selftest sidt ile limit=2047 + taban!=0 denetler (once sadece varsayim vardi).
- [x] build.sh kirik satir: tek satirlik `\n` literali 3 komuta bolundu.
