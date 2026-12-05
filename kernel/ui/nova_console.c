/* NovaOS konsol uygulamasi: vga_* uzerinde ince sarmalayici + cerceve cizici.
   Cizim dili: koseler '+', yatay '-', dusey '|'. Tasma disiplini: koordinat
   disi her piksel sessizce atilir (ekran disi yazim YOK). */
#include "nova_console.h"

void vga_clear(void);
void vga_put(char c);
void vga_write(const char *s);
void vga_write_u32(unsigned v);

void nova_console_clear(void){ vga_clear(); }
void nova_console_put(char c){ vga_put(c); }
void nova_console_write(const char *s){ vga_write(s); }
void nova_console_write_u32(unsigned v){ vga_write_u32(v); }

void nova_console_header(const char *title){
  int i = 0;
  vga_write("== ");
  if(title) for(; title[i] && i < 60; i++) vga_put(title[i]);
  vga_write(" ==\n");
}

void nova_console_status(const char *line){
  int i = 0;
  vga_put('[');
  if(line) for(; line[i] && i < 70; i++) vga_put(line[i]);
  vga_write("]\n");
}

/* Imlec konumsuz cizim: hedef satira yeni satirlarla inilir; VGA kayan ekrani
   cerceveyi gorunur tutar. Cerceve basligi/kenarligi tek kaynaktan cizilir. */
static void frame_ust(int w, const char *title){
  int c, ti = 0;
  vga_put('+');
  for(c = 0; c < w - 2; c++){
    if(title && title[ti] && c >= 2 && c < w - 3) vga_put(title[ti++]);
    else vga_put('-');
  }
  vga_put('+');
  vga_put('\n');
}
static void frame_alt(int w){
  int c;
  vga_put('+');
  for(c = 0; c < w - 2; c++) vga_put('-');
  vga_put('+');
  vga_put('\n');
}
void nova_console_frame(int x, int y, int w, int h, const char *title){
  int r, c;
  if(w < 3) w = 3;
  if(h < 3) h = 3;
  if(x < 0) x = 0;
  if(y < 0) y = 0;
  if(x >= NOVA_CONSOLE_W) return;
  if(w > NOVA_CONSOLE_W - x) w = NOVA_CONSOLE_W - x;
  (void)y;
  frame_ust(w, title);
  for(r = 0; r < h - 2; r++){
    vga_put('|');
    for(c = 0; c < w - 2; c++) vga_put(' ');
    vga_put('|');
    vga_put('\n');
  }
  frame_alt(w);
}
void nova_console_frame_text(int x, int y, int w, int h, const char *title,
                             const char *text, const uint8_t *lens,
                             int cols, int rows, int start, int count){
  int r, c, ic;
  if(w < 3) w = 3;
  if(h < 3) h = 3;
  if(x < 0) x = 0;
  if(y < 0) y = 0;
  if(x >= NOVA_CONSOLE_W) return;
  if(w > NOVA_CONSOLE_W - x) w = NOVA_CONSOLE_W - x;
  (void)y;
  if(!text || !lens || cols <= 0 || rows <= 0 || start < 0 || count <= 0){
    nova_console_frame(x, y, w, h, title);
    return;
  }
  if(start >= rows) start = 0;
  if(count > rows) count = rows;
  ic = h - 2;                     /* gorunur ic satir */
  if(count > ic){ start = (start + (count - ic)) % rows; count = ic; }
  frame_ust(w, title);
  for(r = 0; r < ic; r++){
    int li, n;
    vga_put('|');
    if(r < count){
      li = (start + r) % rows;
      n = lens[li];
      if(n > cols) n = cols;
      if(n > w - 2) n = w - 2;
      for(c = 0; c < n; c++) vga_put(text[li * cols + c]);
      for(; c < w - 2; c++) vga_put(' ');
    }else{
      for(c = 0; c < w - 2; c++) vga_put(' ');
    }
    vga_put('|');
    vga_put('\n');
  }
  frame_alt(w);
}
