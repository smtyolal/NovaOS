# NovaOS Adlandırma ve Dizin Standardı (v1.0 — bağlayıcı)

Bu belge, NovaOS'a eklenecek her dosya, sembol ve test için kuraldır.
Amaç: geriye dönüp baktığımızda çöplük bulmamak. Kuralı bozan kod birleştirilmez.

## 1. Dil

- Kaynak kod tanımlayıcıları (değişken, fonksiyon, dosya, sabit): **İngilizce**.
- Kullanıcıya görünen metinler (shell çıktısı, hata mesajı): **Türkçe** olabilir.
- Yorumlar: kısa Türkçe, gerekçe + sınır yazar ("neden + hangi tavan"). Uzun hikâye yok.

## 2. Dizin haritası (v1.0)

```
src/os/
  boot/        BIOS yükleyici (asm, 446 bayt disiplini) — stage1'e dokunulmaz
  kernel/      Çekirdek v0.x düz dosyaları (kilitli, taşınmaz)
  kernel/fs/   Dosya sistemi katmanı (VFS + sürücüler) — YENİ kod buraya
  kernel/ui/   Arayüz katmanı (konsol, pencere, masaüstü) — YENİ kod buraya
  kernel/lib/  Çekirdek yardımcıları (string, bits) — YENİ kod buraya
  kernel/mm/   (v1.0) bellek yöneticisi buraya taşınacak — ŞİMDİ YOK, yer ayrıldı
  kernel/proc/ (v1.0) süreç yöneticisi — ŞİMDİ YOK, yer ayrıldı
  kernel/drv/  Sürücüler (Faz 8'de açıldı: nova_pci; ata/fat v1.0'da buraya taşınacak)
  kernel/net/  (v1.0) ağ — ŞİMDİ YOK
  user/        Hedef kullanıcı programları (NovaOS'ta çalışır)
  apps/        (v1.0) kullanıcı uygulamaları — ŞİMDİ YOK
  services/    Kurumsal servisler (C++, host'ta derlenir)
  lib/         (v1.0) kullanıcı-alanı kütüphanesi — ŞİMDİ YOK
  tools/       Üretim/test araçları (Python/Perl)
  docs/        Mimari belgeler (bu dosya dahil)
  out/         Derleme çıktıları (geçici, dağıtılmaz)
  dist/        Yayın kalıpları (publish_dist.py üretir)
```

Kural: `kernel/*.c` düz alanına **yeni dosya eklenmez**. Yeni çekirdek kodu
alt dizine gider (`fs/`, `ui/`, `lib/`, `drv/`). Boş yer tutucu dosya/dizin eklenmez —
yukarıda "ŞİMDİ YOK" yazan yerlere dosya konmaz.

## 3. Dosya adı

- Küçük harf, `snake_case`: `<alt-sistem>_<modül>.c` / `.h`
- Örnek: `nova_vfs.c`, `nova_console.c`, `nova_string.c`
- Test üreticisi: `make_<ne>.py`. Doğrulayıcı: `verify_<ne>.py`, `test.py`, `check.pl`.
- Doküman: `docs/BÜYÜK-HARF-TR-KEBAB.md` (örn. `DOSYA-SISTEMI.md`).

## 4. Sembol adı

| Tür | Biçim | Örnek |
|---|---|---|
| Açık fonksiyon | `nova_<alt>_<fiil>` | `nova_vfs_mount`, `nova_console_put` |
| Açık tip | `nova_<ad>_t` | `nova_vfs_t` |
| Açık sabit | `NOVA_<ALT>_<AD>` | `NOVA_VFS_MAX_FILE` |
| Sonuç kodu | `0` = OK, negatif/pozitif = gerekçeli kod | `NOVA_VFS_OK` |
| İç (static) fonksiyon | kısa İngilizce, `_t` yok | `win_ok`, `rd16` |
| Header guard | `NOVA_<YOL>_<DOSYA>_H` | `NOVA_FS_NOVA_VFS_H` |

Yasak: isimsiz sihir sayı (tavanlar `#define` olur), makro-fonksiyon,
`TODO/FIXME` (check.pl yakalar), `gets/strcpy/strcat/sprintf` (check.pl yakalar).

## 5. Katman kuralı

- `fs/` yalnızca `fat.h` + `ata.h` kullanır; `vga` çağırmaz (hata kodu döner).
- `ui/` yalnızca `vga` + `serial` + giriş aygıtları için `io.h` (fare/klavye portları)
  kullanır; diske dokunmaz, bellek ayırmaz.
- `lib/` kimseyi çağırmaz (yalnızca `<stdint.h>`/`<stddef.h>`).
- `kmain.c` orkestrasyondur: katmanları birbirine bağlar, iş mantığı taşımaz.

## 6. Eski adlar (uyumluluk tablosu — silinmez, taşınmaz)

| Eski / mevcut | Durum | Karar |
|---|---|---|
| `boot/boot_v2.asm` | Tarihî tek-sektör örnek | Kilitli, örnek olarak kalır; kanonik yükleyici `boot/loader_v2.asm` |
| `boot/boot_v1.asm` | Hello kalıbı (512B) | Kilitli, gerileme testi için kalır |
| `user/shell.c` | **Host benzetimi** (Linux'ta `stdio` ile derlenir) | Hedef kabuk DEĞİL; başlığına yazıldı. Hedef kabuk çekirdekte (`kmain` satır kabuğu) + v1.0'da `apps/` |
| `kernel/fat.*`, `kernel/ata.*` | Düz alan sürücüleri | v1.0'da `kernel/drv/` altına taşınacak; o güne kadar kanonik yerleri burası |
| `tools/make_iso.py` içeri `build_real_iso` | Kanonik gerçek-ISO üretici | Taşınmaz; `make_full.py` onu çağırır |

Dosya taşımak build + `test.py` + paneli aynı anda bozduğu için v0.x'te
taşıma YOK. Taşıma yalnızca v1.0'da, üçü birden güncellenerek yapılır.

## 7. Yeni kod kabul ölçütü

1. Standarda uygun ad + guard + İngilizce API.
2. `build-full.sh` derler, `kernel_raw.bin ≤ 15872` bayt kalır.
3. `test.py` + `check.pl` yeşil; panel canlı testi yeşil.
4. Belge: ilgili `docs/` dosyasına 5 satırdan az olmayan gerekçe+sınır notu.
5. Kullanılmayan dosya/fonksiyon yok (ölü kod = çöplük).
