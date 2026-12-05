# NovaOS Arayüz (v1.0 yol haritası + konsol katmanı)

Arayüz aceleye gelmez: önce metin disiplini, sonra pencere, sonra grafik.
Her basamak bir öncekinin üstüne biner, altını ezmez.

## 1. Bugün (v0.9 — ham VGA)

- `kernel/vga.c`: 80x25 metin, kayan satır, `put/write/write_u32`. Renksiz,
  imleçsiz, penceresiz. Kabuk doğrudan yazar.

## 2. Konsol katmanı (v0.9.1 — BU ADIMDA EKLENDİ)

`kernel/ui/nova_console.h` / `nova_console.c`: VGA üstünde ince disiplin.

- `nova_console_clear/put/write/write_u32`: `vga_*` üstüne adaş sarmalayıcı —
  kabuk zamanla bunlara geçer, `vga_*` altta kalır (kırılma yok).
- `nova_console_header(ad)`: başlık satırı (`== ad ==`).
- `nova_console_status(satir)`: durum satırı (`[..]` biçimi, kabuğun saniyelik
  satırıyla aynı dil).
- `nova_console_frame(x, y, w, h, baslik)`: kırpmalı metin çerçevesi
  (80x25 dışı koordinat sessizce kırpılır, taşma YOK).
- Kural: `ui/` diske dokunmaz, bellek ayırmaz, global tutmaz.

## 3. Sıradaki (v1.0 — sırayla)

1. **Faz 11.1 — YAPILDI (v0.9.2):** kabuk + syscall konsola geçti (`vga_*`
   çağrısı `kmain`/`syscall` içinde kalmadı; tek gerçek kaynak `nova_console`).
2. **Faz 11.2 — YAPILDI (v0.9.2):** pencere yöneticisi (`kernel/ui/nova_win.*`):
   en çok 4 çerçeve, tek odak, `nova_win_route` ile girdi yönlendirme; kabukta
   `pencere` demosu (Tab=odak, q=çıkış). Odak disiplini: görünmez/kapalı
   pencere girdi almaz; `strcpy` yasağına uygun elle başlık kopyalama.
3. **Faz 11.3 — YAPILDI (v0.9.3):** pencere içeriği: her pencerede 6 satır ×
   40 sütun halka tampon (`nova_win_write/put/clear`); taşma = kaydırma
   (en eski satır düşer), geri-al satır içi siler. Çizim `nova_console_frame_text`
   ile içerikli (kenarlık/baslık çizimi `frame_ust/frame_alt` tek kaynağı —
   `frame` de onu kullanır, ikiz çizim yok). Kabuk `pencere` demosu artık
   yazıyı gösteriyor (odaklı pencereye işlenir, diğeri donuk).
4. **Faz 12 — YAPILDI (v1.0):** grafik kip (`kernel/ui/nova_fb.*`): VGA mod
   13h 320x200x256, doğrudan kayıt programlama (BIOS YOK — korumalı kipteyiz,
   kanonik IBM tabloları). Yazıtipi metin kipindeki karakter üreteç RAM'inden
   (düzlem 2) çalışma anında okunur (ROM tablosu gömülmez, 768 bayt ham imajdan
   yenmez); `A` dolu + boşluk boş değilse kip değişimi YAPILMAZ (fail-closed).
   Palet: 16 CGA + 6x6x6 küp + gri. Metin kip geri-dönüşü korunur
   (`nova_fb_mode03` + 16-renk paleti geri yüklenir). Kabuk: `grafik` demosu.
5. **Faz 13 — YAPILDI (v1.0):** masaüstü (`kernel/ui/nova_desk.*` + `nova_mouse.*`):
   üst çubuk (ad + saat + fare) + uygulama menüsü (kabuk/durum/saat/fare) +
   içerik penceresi (`nova_win_draw_over` ile silmeden çizim) + alt ipucu.
   Fare PS/2 yoklamalı sürücü (IRQ12 YOK; yoksa klavye tek başına yeter,
   fail-soft). Klavye birincil (1-4/Tab/Enter, q=çıkış); fare imleci menüyü
   vurgular, sol tık açar. Mini-kabuk (yardım/ver/saat/çıkış) masaüstünün
   içindedir. Kabuk: `masa` (modal), `fare` (yoklama raporu).
6. **Faz 14 — YAPILDI (v1.0):** TEK ISO kurulum (`kernel/ui/nova_setup.*` +
   `tools/embed_mbr.py`): Windows-kurulumu tarzi sihirbaz — Hos geldin →
   Disk sec → Onay → Kopya (ilerleme cubugu) → Bitti. Kaynak RAM'dedir:
   yukleyici (stage2 girisi) 0x7C00'deki 40 sektorluk kalibi 0x15000'e
   saklar (cekirdek/yigin/paging disi); sihirbaz hedef diske buradan yazar
   (LBA0=gomulu MBR, LBA1..40=kalip; sektor sektor yaz → geri-oku-karsilastir,
   ilk hatada DUR). ISO'dan acilista da HDD'den acilista da ayni kod calisir,
   ikinci kaynak disk GEREKMEZ. 320x200 grafik (fb) + fare tiklamasi; grafik
   acilmazsa metin kipli ayni akis (fail-soft, klavye her zaman yeter:
   Enter=ileri, v=geri, q=cikis). Son sayfa: yeniden baslat (0x64/0xFE) veya
   kabuga don. Kabuk: `kur` (modal).

## 4. Kabul kuralları (arayüz için)

- Her pencere/çerçeve ekran dışına taşamaz (kırpma test edilir).
- Klavye odağı her zaman tek pencerededir; girdisiz pencereye yazı gitmez.
- Grafik kipte metin kabuk çalışmaya devam eder (geri uyumluluk).
- Masaüstünde faresiz klavye, klavyesiz fare tek başına yeter; ikisi de
  yoksa masaüstü açılmaz (fail-soft). Fare yokluğu hata değildir.
- Kurulum sihirbazinda kaynak RAM'dir (diske kaynak okuma yolu yoktur);
  hedef yazma yalnizca Onay sayfasindan gecer; kopya sektor-dogrulamalidir.
