// NovaOS konsol katmani — VGA uzerinde ince metin disiplini (arayuzun temeli)
// Katman: kernel/ui. Kullandiklari: vga_* + serial YOK. YASAK: disk erisimi,
//   bellek ayirma, global durum. Tum koordinatlar 80x25 icine kirpilir.
// Gerekce + yol haritasi: docs/ARAYUZ.md. Adlandirma: docs/ADLANDIRMA.md.
#ifndef NOVA_UI_NOVA_CONSOLE_H
#define NOVA_UI_NOVA_CONSOLE_H
#include <stdint.h>

#define NOVA_CONSOLE_W 80
#define NOVA_CONSOLE_H 25

void nova_console_clear(void);
void nova_console_put(char c);
void nova_console_write(const char *s);
void nova_console_write_u32(unsigned v);
/* Baslik satiri: "== ad ==" + yeni satir. ad BOS olabilir. */
void nova_console_header(const char *title);
/* Durum satiri: "[...]" + yeni satir. Kabuk saniyelik satiriyla ayni dil. */
void nova_console_status(const char *line);
/* Metin cercevesi: (x,y) sol-ust, w/h dis olcu (kenarlik dahil, en az 3x3).
   Ekran disi kirpilir; baslik genisse kesilir. */
void nova_console_frame(int x, int y, int w, int h, const char *title);
/* Metinli cerceve: text rows satir x cols sutunluk duz tampon + her satirin
   gecerli uzunlugu (lens). count gecerli satir, start en eski satirin indisi
   (halka tampon). Gorunur alan (h-2) satirla sinirli (en yeniler altta);
   satir (w-2) genisliginde kirpilir, kisa satir boslukla dolar. Gecersiz
   boyut sessizce bos cerceveye duser (durma yok). */
void nova_console_frame_text(int x, int y, int w, int h, const char *title,
                             const char *text, const uint8_t *lens,
                             int cols, int rows, int start, int count);
#endif
