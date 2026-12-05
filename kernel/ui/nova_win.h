// NovaOS pencere yoneticisi — metin kipli cok cerceve + tek odak (Faz 11.2)
// Katman: kernel/ui. Kullandiklari: nova_console (cizim). YASAK: disk erisimi,
//   bellek ayirma, genel ekran durumu (cizim her seferinde bastan yapilir).
// Odak disiplini: girdi yalnizca odakli pencereye gider (nova_win_route);
//   gorunmez/kapali pencere girdi ALAMAZ. Koordinatlar 80x25 icine kirpilir.
// Gerekce + yol haritasi: docs/ARAYUZ.md §11.2. Adlandirma: docs/ADLANDIRMA.md.
#ifndef NOVA_UI_NOVA_WIN_H
#define NOVA_UI_NOVA_WIN_H

#define NOVA_WIN_MAX 4         /* ayni anda acik cerceve tavani */
#define NOVA_WIN_TITLE_MAX 20 /* baslik tavani (NUL haric) */
#define NOVA_WIN_ROWS 6       /* pencere basina satir tavani (halka tampon) */
#define NOVA_WIN_COLS 40      /* satir basina sutun tavani */

void nova_win_init(void);
/* Cerceve ac: basarida 0..NOVA_WIN_MAX-1 arasi kimlik, doluysa -1. */
int nova_win_open(int x, int y, int w, int h, const char *title);
void nova_win_close(int id);
/* Odak degistir: gecersiz/kapali id sessizce yoksayilir. */
void nova_win_focus(int id);
int nova_win_focused(void);   /* -1 = hic odak yok */
int nova_win_count(void);
/* Icerik: acik pencereye satir tamponlu yazim (tasma = kaydirma). Kapali/
   gecersiz id sessizce yoksayilir. Denetim-disi bayt '.' olur (kabuk disiplini).
   Geri-al (8/127) satir ici siler; satir basi geri-al yoksayilir. */
void nova_win_write(int id, const char *s);
void nova_win_put(int id, char c);
void nova_win_clear(int id);
/* Tum cerceveleri icerikleriyle bastan ciz (odakli baslik " *" ile biter). */
void nova_win_draw(void);
/* Aynisi ancak ekrani temizlemez: once cubuk/menu cizenler (masaistu) icin. */
void nova_win_draw_over(void);
/* Tusu odakli pencereye yonlendir: islenen tus sayisi (0/1). */
int nova_win_route(char c);
#endif
