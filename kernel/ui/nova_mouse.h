// NovaOS PS/2 fare — yoklamali surucu (Faz 13, fail-soft)
// Katman: kernel/ui (giris aygiti; ADLANDIRMA katman kurali). Kullandiklari:
//   io.h (8042 portlari). YASAK: disk erisimi, bellek ayirma, IRQ baglama.
// Yontem: 8042 uzerinden yardimci aygiti ac + varsayilan + akis; IRQ12 YOK,
//   paketler durum yoklamasiyla okunur (klavye birincil giris olarak kalir).
// Paket: 3 bayt; bayt0 bit3=1 eszaman; bit4/5/6/7: X-isaret/Y-isaret/tasma.
// Fare yoksa/kilitlenirse init -1 doner; yoklama -1 = veri yok (normal).
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/ARAYUZ.md Faz 13.
#ifndef NOVA_UI_NOVA_MOUSE_H
#define NOVA_UI_NOVA_MOUSE_H
#include <stdint.h>

/* Fareyi ac: 0=var, -1=yok (yokluk normaldir: klavyeyle devam). */
int nova_mouse_init(void);
int nova_mouse_present(void);
/* Paket yokla: 0=paket islendi (*dx,*dy gorece, *btn dugme biti 0-2),
   -1=veri yok. Tasma bitleri yoksayilir; dx/dy -255..255 kirpilir. */
int nova_mouse_poll(int *dx, int *dy, int *btn);
#endif
