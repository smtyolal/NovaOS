# VirtualBox'ta Test — IMG ve ISO (v0.3 guncel)

## Yol A: IMG (floppy/HDD, 512 bayt)
1. Bu sayfadaki "NovaOS-v1.img indir" veya Linux'ta `./build.sh -> out/novaos-v1.img`.
2. VM: Other/Other-Unknown, 512MB, disksiz.
3. Storage > Floppy'ye .img'yi tak (yoksa IDE'ye HDD olarak).
4. EFI KAPALI. Baslat -> `NovaOS v1 - VirtualBox OK`.

## Yol B: ISO (DVD, 64KB, El Torito) — ISTEDIGIN KALIP
1. Bu sayfadaki "NovaOS-v03.iso indir" veya Linux'ta:
   `python3 tools/make_iso.py` -> `out/novaos-v03.iso`
   (`build.sh` bunu otomatik yapar.)
2. Teknik: 32 sektor x 2048 bayt. PVD(16) + BootRecord(17, EL TORITO) + Terminator(18)
   + Katalog(19, checksum'li, 0x88 bootable, no-emulation, RBA=20, count=1)
   + Boot imaji(20, ilk 512 bayt = novaos-v1.img) + path/root tablolari.
3. VM: Storage > Optical Drive > Choose disk > .iso. Boot Order: Optical en ustte.
4. EFI KAPALI. Baslat: BIOS "CD-ROM Boot" yazar, sonra ayni mesaj gelir.

## Boot yapmazsa
- "No bootable medium": imaj takili degil veya EFI acik.
- IMG icin "Boot failure": boyut 512 degil / imza 55 AA degil (Test dugmesi denetler).
- ISO icin siyah ekran: Optical boot sirada degil veya EFI acik. VBoxVGA dene.
- Hala olmuyorsa: once IMG ile dene (en basit yol), sonra ISO'ya gec.

## Yol C: TAM cekirdek (v0.4, WSL/Linux gerekli)
1. `chmod +x build-full.sh && ./build-full.sh` -> out/novaos-full.img + out/novaos-full.iso
2. IMG: Storage > Hard Disk'e ekle (20KB ham). ISO: Optical Drive'a tak.
3. EFI KAPALI. Baslat. Beklenen sirayla:
   - "NovaOS LDR v2 OK" (stage1)
   - "NovaOS v0.4 yukleyici: korumali mod OK" + "Cekirdek kopya+checksum OK"
   - "NovaOS v0.4 cekirdek" + "PAGING OK" + "HEAP OK" + "SELFTEST OK" + "KOD KILITLI"
   - Klavye yanki + her saniye [Nsn heap_bos=... firtina=0]
4. Bunlari gormezsen hangi satirda durdugunu not et (hata ayiklama: LDR mesajlari kademelidir).
 v0.5 stats ornegi: [12sn work=183400 switch=97 heap=65000]

## Yol E: GERCEK DONANIM — USB/DVD ile gercek PC (v0.9, Faz 9.1)
1. Kalip: `./build-full.sh` -> `out/novaos-full.iso` (GERCEK ISO9660, 44 sektor, hibrit MBR +
   El Torito + LOADER.BIN/KERNEL.BIN/README.TXT) veya `out/novaos-hdd.img` (41 sektor: MBR + kalip).
   Paneldeki "Gercek ISO indir / HDD imaji indir" ayni dosyalari `dist/` uzerinden verir.
2. USB'ye yaz: `lsblk` ile adi dogrula, `sudo dd if=novaos-full.iso of=/dev/sdX bs=4M status=progress oflag=sync`
   (YANLIS DISK VERI KAYBIDIR). Windows: Rufus DD modu / balenaEtcher. HDD kurulum: ayni komutla `novaos-hdd.img`.
3. BIOS: Legacy/CSM ACIK, Secure Boot KAPALI, EFI KAPALI; USB'yi boot sirasinda uste al.
4. Beklenen: `MBR/HYB E OK` (E=EDD, C=CHS yedegi) -> `NovaOS LDR v2 OK` -> `SELFTEST OK` -> `KOD KILITLI`.
5. Sorun giderme: acilmiyorsa CSM/Legacy; `DISK HATA` = BIOS okuyamadi (baska port/kablo);
   `BOLUM YOK` = MBR aktif bolum bulamadi (hdd.img'yi bastan yaz); AHCI-only makinede `disk` "yok" der (normaldir).
6. Dogrulama (uretimde): `python3 tools/verify_iso.py` ISO+HDD'yi geri-okuyarak denetler
   (PVD/BR/katalog/boot/NKRN/kok dizin/hibrit tablo); `test.py` 14. bolum kaynaklari dener.
7. v1.0 kabuk komutlari (hepsi gercek donanimda da calisir):
   `help, ver, disk, ls [YOL], cat DOSYA, ac YOL, yaz AD.EXT metin, vfs, novafs,
   pencere, masa, grafik, fare, gorev, pci, cerceve, syscall, elf, user, kur, clear`.
   `yaz` gercek diske yazar (dikkat: test diskinde deneyin); `grafik` standart
   VGA ister (uyumsuz kartta metinde kalir + hata yazar).

## Yol G: TEK ISO ile kurulum (v1.0, Faz 14 — Windows tarzi)
1. WSL'de `./build-full.sh` ile `out/novaos-full.iso` uret (TEK kalip — bu kadar, baska dosya gerekmez).
2. VirtualBox: ISO'yu Optical surucuye tak + BOS bir HDD ekle (birincil kanal master/slave fark etmez; sihirbaz ikisini de listeler). EFI KAPALI.
3. Ac, kabukta `kur` yaz.
4. Sihirbaz: SIMDI KUR → hedef diski sec (w ile degistir) → KUR onayi → ilerleme cubugu → Bitti.
5. `Yeniden baslat` de, VM ayarlarinda HDD'yi ilk siraya al (veya ISO'yu cikar), ac. `dd` YOK, ikinci imaj YOK.
6. Hata sayfalari: "Bellek goruntu yok" = yukleyici saklayamadi (yeniden baslat); "Hedef yok" = HDD takili degil/kapali; "Kopya hatasi" = sektor numarasini not et.
7. Grafik acilmazsa ayni akis metin kipinde sorulur (Enter/E/v/q tuslari).
8. Gercek PC: TEK ISO'yu dd/Rufus ile USB'ye yaz → USB'den ac → icteki HDD'ye kur (Secure Boot kapali, Legacy acik).

## Yol H: GitHub ile derleme (tarayici, komut satiri YOK — WSL istemez)
1. github.com'da yeni BOS depo ac (Add a README isaretli).
2. novaos-src.zip'i bilgisayarinda ac; icindeki TUM dosya/klasorleri
   (.github dahil) deponun web sayfasina surukle-birak + Commit (yesil dugme).
   Klasor yapisi aynen korunmali: kokte build-full.sh, github-build.yml...
3. Ustte Actions sekmesi -> solda "NovaOS tam kalip" -> sagda "Run workflow"
   (gri dugme) -> yesil tik cikana kadar bekle (3-6 dk).
4. Is satirina tikla, en altta Artifacts: "novaos-full"u indir. Zipin icinde
   `novaos-full.iso` (TEK kurulum kalibi) + `novaos-full.img` var.
5. Sonrasi Yol G ile ayni: ISO'yu VirtualBox Optical'a tak + bos HDD ekle,
   ac, kabukta `kur`.
6. Not: workflow once test.py + check.pl kosar; kaynak bozuksa is kirmiziya
   doner (hangi test kaldiysa logda gorunur). Ayrica WSL'de derleyici
   DERLEMENE gerek yok: `sudo apt install nasm gcc-multilib python3` sonra
   `chmod +x build-native.sh && ./build-native.sh` (sistem gcc ile derler).

## Yol F: GERCEK DONANIM MATRIKSI (gonullu raporlari — tablo buyur)
| # | Anakart / cihaz | BIOS modu | Ortam | Sonuc | Not |
|---|---|---|---|---|---|
| 1 | (ornek) VirtualBox 7.x | Legacy | ISO (DVD) | OK | referans: `MBR E OK` + `SELFTEST OK` |
| - | - | - | - | - | (gercek donanim raporu bekleniyor) |
Rapor icerigi: `MBR E/C OK` harfi + `SELFTEST OK` var mi + `disk` ciktisi
(ATA VAR/yok) + `pci` IDE satiri.

## Yol D: FAT test diski + QEMU seri log (v0.6.4, onerilen)
1. `python3 tools/make_fat.py` -> out/fat12.img (1.44MB) + out/fat16.img (16MB MBR).
2. QEMU (hizli, logsuz kalmaz):
   `qemu-system-i386 -hda out/novaos-full.img -fda out/fat12.img -serial file:out/serial.log -boot a`
   Beklenen: `disk` ATA VAR, `ls` HELLO.TXT/TEST.TXT/OKU.BEN, `cat HELLO.TXT` icerik.
   serial.log: `NovaOS v0.6.2 boot`, `GDT+TSS OK`, `SELFTEST OK`, her saniye `tick`.
3. VBox: novaos-full.img birincil HDD + fat16.img ikinci HDD (IDE secondary). EFI kapali.
   Komutlar: `help, ver, disk, ls, cat HELLO.TXT, vfs, novafs, pencere, masa, grafik, fare, gorev, pci, kur, cerceve, syscall, elf, user, clear`.
   `user` ring3 gidis-donus yapar: ekranda `RING3 OK` + `user_demo=0` beklenir.
   `gorev` 3 yalitilmis gorev kosturur: `GOREV0/1/2 OK` + `done=3` beklenir.
   `pci` en az IDE denetleyiciyi listeler; `fare` fare yoksa `YOK` yazar (normaldir).
