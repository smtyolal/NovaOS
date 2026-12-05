# NovaOS — Kurumsal Akıllı İşletim Sistemi (v1.0: tum fazlar tamamlandi)
## Hizli test (donanimsiz)
- Bu sayfadaki ISO/IMG indir dugmeleri (hello kalibi, VirtualBox kanitli).
- Standart: `docs/ADLANDIRMA.md` (adlandirma + dizin + katman kurallari).
- Dosya sistemi: `docs/DOSYA-SISTEMI.md` (VFS + yazma + yol + NovaFS: `kernel/fs/nova_*`).
- Arayuz: `docs/ARAYUZ.md` (konsol/pencere: `kernel/ui/nova_console.*`, `nova_win.*`; grafik: `nova_fb.*`; masaustu+fare: `nova_desk.*`, `nova_mouse.*`).
- Kurumsal: `kernel/drv/nova_pci.*` (kesif) + `services/auth.cpp`, `services/logger.cpp` (rol + halka log).
- Gercek donanim matriksi: `docs/VIRTUALBOX.md` Yol F (gonullu raporlari beklenir).
## Kabuk komutlari (v1.0)
`help, ver, disk, ls [YOL], cat DOSYA, ac YOL, yaz AD.EXT metin, vfs, novafs, pencere, masa, grafik, fare, gorev, pci, cerceve, syscall, elf, user, clear`.
## Tam cekirdek (WSL/Linux)
```bash
cd src/os
chmod +x build-full.sh build.sh && ./build-full.sh
# out/novaos-full.img (ham) + out/novaos-hdd.img (kurulum: MBR+aktif bolum) + out/novaos-full.iso (GERCEK ISO9660) -> VirtualBox (EFI kapali) veya gercek PC (Yol E: USB'ye dd, Legacy+SecureBoot kapali)
# Beklenen: "MBR/HYB E OK" + "NovaOS LDR v2 OK" + "SELFTEST OK" + yanki
```
## Duzen: boot/loader_v2.asm (8sec) + kernel/ (kentry,paging,heap,selftest,mem_fast) + tools/make_full.py
