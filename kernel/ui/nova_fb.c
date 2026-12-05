/* NovaOS mod-13h surucusu: kip programlama + palet + hucre metni.
   Port disiplini: tum yazmalar outb ile, CRTC korumasi kaldirilarak.
   Metin geri-donusu ayni tablolarin metin karsiliklariyla (kanonik degerler). */
#include "nova_fb.h"
#include "../io.h"

#define FB ((volatile uint8_t*)0xA0000u)

static uint8_t font[96 * 8];  /* BSS: 0x20..0x7F glifleri (ham imaji sismez) */
static int hazir = 0;

static void w_seq(uint8_t i, uint8_t v){ outb(0x3C4, i); outb(0x3C5, v); }
static void w_crtc(uint8_t i, uint8_t v){ outb(0x3D4, i); outb(0x3D5, v); }
static void w_gdc(uint8_t i, uint8_t v){ outb(0x3CE, i); outb(0x3CF, v); }
static uint8_t r_gdc(uint8_t i){ outb(0x3CE, i); return inb(0x3CF); }
/* Nitelik denetleyici: once 0x3DA okunur (flip-flop sifirlanir). */
static void w_attr(uint8_t i, uint8_t v){
  (void)inb(0x3DA);
  outb(0x3C0, (uint8_t)(i | 0x20u));
  outb(0x3C0, v);
}
static void w_misc(uint8_t v){ outb(0x3C2, v); }
static void dac_renk(uint8_t i, uint8_t r, uint8_t g, uint8_t b){
  outb(0x3C8, i);
  outb(0x3C9, r); outb(0x3C9, g); outb(0x3C9, b);
}

/* Kanonik mod-13h tablolari (IBM VGA BIOS degerleri). */
static const uint8_t seq13[5]  = {0x03, 0x01, 0x0F, 0x00, 0x0E};
static const uint8_t crtc13[25] = {
  0x5F,0x4F,0x50,0x82,0x54,0x80,0xBF,0x1F,0x00,0x41,
  0x00,0x00,0x00,0x00,0x00,0x9C,0x0E,0x8F,0x28,0x40,
  0x96,0xB9,0xA3,0xFF,0x00
};
static const uint8_t gdc13[9] = {0x00,0x00,0x00,0x00,0x00,0x40,0x05,0x0F,0xFF};
static const uint8_t attr13[21] = {
  0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
  0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
  0x41,0x00,0x0F,0x00,0x00
};
/* Kanonik metin kip (mod 3, 80x25 renkli) tablolari. */
static const uint8_t seq03[5]  = {0x03, 0x00, 0x03, 0x00, 0x02};
static const uint8_t crtc03[25] = {
  0x5F,0x4F,0x50,0x82,0x55,0x81,0xBF,0x1F,0x00,0x4F,
  0x0D,0x0E,0x00,0x00,0x00,0x50,0x9C,0x0E,0x8F,0x28,
  0x1F,0x96,0xB9,0xA3,0xFF
};
static const uint8_t gdc03[9] = {0x00,0x00,0x00,0x00,0x00,0x10,0x0E,0x00,0xFF};
static const uint8_t attr03[21] = {
  0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
  0x08,0x09,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,
  0x0C,0x00,0x0F,0x08,0x00
};

/* CRTC koruma bitini kaldir (dizin 0x11 bit7). */
static void crtc_koruma_ac(void){
  outb(0x3D4, 0x11);
  {
    uint8_t v = inb(0x3D5);
    outb(0x3D5, (uint8_t)(v & 0x7Fu));
  }
}

static void kip_programla(const uint8_t *seq, const uint8_t *crtc,
                          const uint8_t *gdc, const uint8_t *attr,
                          uint8_t misc){
  int i;
  w_misc(misc);
  /* sira: once eszamanli sifirlama, tablolar, sonra calistir */
  w_seq(0, 0x01);
  for(i = 1; i < 5; i++) w_seq((uint8_t)i, seq[i]);
  crtc_koruma_ac();
  for(i = 0; i < 25; i++) w_crtc((uint8_t)i, crtc[i]);
  for(i = 0; i < 9; i++) w_gdc((uint8_t)i, gdc[i]);
  for(i = 0; i < 21; i++) w_attr((uint8_t)i, attr[i]);
  w_seq(0, 0x03);
}

/* 256-renk paleti: 0-15 CGA + 16-231 renk kupu (6x6x6) + 232-255 gri. */
static void palet_256(void){
  int i;
  static const uint8_t cga[16 * 3] = {
    0,0,0, 0,0,42, 0,42,0, 0,42,42, 42,0,0, 42,0,42, 42,21,0, 42,42,42,
    21,21,21, 21,21,63, 21,63,21, 21,63,63, 63,21,21, 63,21,63, 63,63,21, 63,63,63
  };
  for(i = 0; i < 16; i++) dac_renk((uint8_t)i, cga[i*3], cga[i*3+1], cga[i*3+2]);
  for(i = 16; i < 232; i++){
    int k = i - 16, b = k % 6, g = (k / 6) % 6, r = (k / 36) % 6;
    dac_renk((uint8_t)i, (uint8_t)(r * 63 / 5), (uint8_t)(g * 63 / 5), (uint8_t)(b * 63 / 5));
  }
  for(i = 232; i < 256; i++){
    uint8_t v = (uint8_t)((i - 232) * 63 / 23);
    dac_renk((uint8_t)i, v, v, v);
  }
}

/* Metin kip 16-renk paleti (standart CGA degerleri, 6-bit). */
static void palet_metin(void){
  int i;
  static const uint8_t cga[16 * 3] = {
    0,0,0, 0,0,42, 0,42,0, 0,42,42, 42,0,0, 42,0,42, 42,21,0, 42,42,42,
    21,21,21, 21,21,63, 21,63,21, 21,63,63, 63,21,21, 63,21,63, 63,63,21, 63,63,63
  };
  for(i = 0; i < 16; i++) dac_renk((uint8_t)i, cga[i*3], cga[i*3+1], cga[i*3+2]);
}

/* Yazi tipi okuma: duzlem 2'yi dogrusal erisime ac, 96 glifi kopyala, geri al.
   Kaydedilen kayitlar aynen geri yazilir (kip bozulmaz). */
int nova_fb_init(void){
  uint8_t k_seq2, k_seq4, k_gdc4, k_gdc5, k_gdc6;
  int c, r, bosluk_sifir = 1, a_dolu = 0;
  if(hazir) return 0;
  /* mevcut degerleri sakla */
  outb(0x3C4, 0x02); k_seq2 = inb(0x3C5);
  outb(0x3C4, 0x04); k_seq4 = inb(0x3C5);
  k_gdc4 = r_gdc(4); k_gdc5 = r_gdc(5); k_gdc6 = r_gdc(6);
  /* duzlem 2 dogrusal okuma */
  w_seq(0x02, 0x04);
  w_seq(0x04, 0x06);
  w_gdc(4, 0x02);
  w_gdc(5, 0x00);
  w_gdc(6, 0x05);
  for(c = 0; c < 96; c++){
    volatile const uint8_t *p = (volatile const uint8_t*)(0xA0000u + (uint32_t)(c + 0x20) * 32u);
    for(r = 0; r < 8; r++) font[c * 8 + r] = p[r];
  }
  /* geri yukle */
  w_seq(0x02, k_seq2);
  w_seq(0x04, k_seq4);
  w_gdc(4, k_gdc4);
  w_gdc(5, k_gdc5);
  w_gdc(6, k_gdc6);
  /* dogrula: 'A' dolu, bosluk bos olmali (ROM yazitipi varsayimi) */
  for(r = 0; r < 8; r++){
    if(font[('A' - 0x20) * 8 + r]) a_dolu = 1;
    if(font[0 * 8 + r]) bosluk_sifir = 0;
  }
  if(!a_dolu || !bosluk_sifir) return -1;
  hazir = 1;
  return 0;
}

int nova_fb_ready(void){ return hazir; }

int nova_fb_mode13(void){
  if(!hazir) return -1;
  kip_programla(seq13, crtc13, gdc13, attr13, 0x63);
  palet_256();
  nova_fb_clear(1);
  return 0;
}

void nova_fb_mode03(void){
  kip_programla(seq03, crtc03, gdc03, attr03, 0x67);
  palet_metin();
}

void nova_fb_clear(uint8_t renk){
  for(int i = 0; i < NOVA_FB_W * NOVA_FB_H; i++) FB[i] = renk;
}

void nova_fb_px(int x, int y, uint8_t renk){
  if(x < 0 || y < 0 || x >= NOVA_FB_W || y >= NOVA_FB_H) return;
  FB[(uint32_t)y * NOVA_FB_W + (uint32_t)x] = renk;
}

void nova_fb_char(int cx, int cy, char ch, uint8_t fg){
  unsigned u = (unsigned char)ch;
  int r, b;
  const uint8_t *g;
  if(!hazir) return;
  if(cx < 0 || cy < 0 || cx >= NOVA_FB_COLS || cy >= NOVA_FB_ROWS) return;
  if(u < 0x20 || u > 0x7F) u = '.';
  g = &font[(u - 0x20) * 8];
  for(r = 0; r < 8; r++){
    for(b = 0; b < 8; b++){
      if(g[r] & (uint8_t)(0x80u >> b))
        nova_fb_px(cx * 8 + b, cy * 8 + r, fg);
    }
  }
}

void nova_fb_text(int cx, int cy, const char *s, uint8_t fg){
  int i;
  if(!s) return;
  for(i = 0; i < 64 && s[i]; i++) nova_fb_char(cx + i, cy, s[i], fg);
}

void nova_fb_rect(int x, int y, int w, int h, uint8_t renk){
  int i, j;
  if(w <= 0 || h <= 0) return;
  for(j = 0; j < h; j++)
    for(i = 0; i < w; i++)
      nova_fb_px(x + i, y + j, renk);
}
