// NovaOS grafik cerceve tamponu — VGA mod 13h 320x200x256 (Faz 12)
// Katman: kernel/ui. Kullandiklari: io.h (VGA portlari). YASAK: disk erisimi,
//   bellek ayirma. Metin kip geri-donusu korunur (nova_fb_mode03).
// Yontem: dogrudan VGA programlama (BIOS YOK — korumali kipteyiz).
//   Kayit tablolari IBM VGA BIOS degerleri (yaygin mode-13h/mode-3 dokumani).
// Yazi tipi: metin kipindeki VGA karakter uretec RAM'indan (duzlem 2) calisma
//   aninda okunur — ROM/uretec tablosu gomulmez, 768 bayt ham imajdan yenir.
//   Gecerlilik: 'A' glifi sifir-degil + bosluk glifi sifir olmali; degilse
//   init basarisiz doner ve kip degisimi YAPILMAZ (fail-closed).
// Cozunurluk disi cizim sessizce atilir (konsol kirpma disipliniyle ayni).
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/ARAYUZ.md Faz 12.
#ifndef NOVA_UI_NOVA_FB_H
#define NOVA_UI_NOVA_FB_H
#include <stdint.h>

#define NOVA_FB_W 320
#define NOVA_FB_H 200
#define NOVA_FB_COLS 40   /* 8x8 hucreyle metin sutunu */
#define NOVA_FB_ROWS 25

/* Yazi tipini VGA duzlem 2'den oku + dogrula. 0=hazir, -1=yok (metinde kal). */
int nova_fb_init(void);
int nova_fb_ready(void);
/* Kip degisimi: 0=basari. mode13 basarisizsa metin kip bozulmaz. */
int nova_fb_mode13(void);
void nova_fb_mode03(void);  /* metin kip + 16 renk paleti geri yuklenir */
void nova_fb_clear(uint8_t renk);
void nova_fb_px(int x, int y, uint8_t renk);
void nova_fb_char(int cx, int cy, char ch, uint8_t fg);
void nova_fb_text(int cx, int cy, const char *s, uint8_t fg);
void nova_fb_rect(int x, int y, int w, int h, uint8_t renk);
#endif
