// NovaOS grafikli kurulum sihirbazi — Windows-kurulumu tarzinda adim adim (Faz 14)
// Katman: kernel/ui. Kullandiklari: nova_fb + nova_mouse + nova_console +
//   ata (kaynak/hedef sektor aktarimi) + keyboard + pit + io (yeniden baslat).
// YASAK: bellek ayirma, BSS sisme (sektor tamponlari yiginda), panic() (kodla
//   donulur), vga_put/vga_write (cizim fb/konsol disipliniyle). Disk kurali:
//   KAYNAK diske asla yazilmaz; hedefe yazmadan once ONAY sayfasi sarttir.
//   Kopya: LBA0..40 (41 sektor: MBR + 40 sektorluk kalip) sirayla oku -> yaz ->
//   geri-oku-karsilastir; ilk hatada DUR (yari kalip acilmaz).
// Giris: klavye her zaman yeter (Enter=ileri, v=geri/vazgec, q=cikis);
//   fare varsa dugmelere tiklanir. Grafik acilmazsa metin kipli ayni akis.
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/ARAYUZ.md Faz 14.
#ifndef NOVA_UI_NOVA_SETUP_H
#define NOVA_UI_NOVA_SETUP_H

#define NOVA_SETUP_SECTORS 41  /* LBA0 MBR + LBA1..40 kalip */

/* Modal kurulum: 0=kuruldu (kopya+dogurma OK), 1=vazgecildi/cikildi,
   -1=giris yok veya kaynak/hedef yok veya kopya hatasi. */
int nova_setup_run(void);

#endif
