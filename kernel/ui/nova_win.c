/* NovaOS pencere yoneticisi: sabit dizili, tahsissiz, sinirli. Her pencere halka
   satir tamponu tasir (tasma = en eski satir duser); cizim icerikle birlikte
   konsol katmanindan gecer. Tum donguler tavanli; tum indisler kirpmali. */
#include "nova_win.h"
#include "nova_console.h"

struct nova_win {
  uint8_t acik;
  int x, y, w, h;
  char baslik[NOVA_WIN_TITLE_MAX + 1];
  char metin[NOVA_WIN_ROWS * NOVA_WIN_COLS]; /* duz tampon: satir*COLS+sutun */
  uint8_t uzun[NOVA_WIN_ROWS];               /* satir gecerli uzunluklari */
  uint8_t ilk;    /* en eski satir indisi */
  uint8_t sayi;   /* gecerli satir sayisi */
};

static struct nova_win wins[NOVA_WIN_MAX];
static int odak = -1;

void nova_win_init(void){
  int i, k;
  for(i = 0; i < NOVA_WIN_MAX; i++){
    wins[i].acik = 0;
    wins[i].x = wins[i].y = 0;
    wins[i].w = wins[i].h = 0;
    wins[i].ilk = 0;
    wins[i].sayi = 0;
    for(k = 0; k <= NOVA_WIN_TITLE_MAX; k++) wins[i].baslik[k] = 0;
    for(k = 0; k < NOVA_WIN_ROWS * NOVA_WIN_COLS; k++) wins[i].metin[k] = 0;
    for(k = 0; k < NOVA_WIN_ROWS; k++) wins[i].uzun[k] = 0;
  }
  odak = -1;
}

int nova_win_open(int x, int y, int w, int h, const char *title){
  int i, k;
  if(w < 3) w = 3;
  if(h < 3) h = 3;
  if(x < 0) x = 0;
  if(y < 0) y = 0;
  for(i = 0; i < NOVA_WIN_MAX; i++){
    if(!wins[i].acik){
      wins[i].acik = 1;
      wins[i].x = x; wins[i].y = y;
      wins[i].w = (x + w > NOVA_CONSOLE_W) ? (NOVA_CONSOLE_W - x) : w;
      if(wins[i].w < 3) wins[i].w = 3;
      wins[i].h = h;
      wins[i].ilk = 0;
      wins[i].sayi = 0;
      for(k = 0; k <= NOVA_WIN_TITLE_MAX; k++) wins[i].baslik[k] = 0;
      for(k = 0; k < NOVA_WIN_ROWS * NOVA_WIN_COLS; k++) wins[i].metin[k] = 0;
      for(k = 0; k < NOVA_WIN_ROWS; k++) wins[i].uzun[k] = 0;
      for(k = 0; k < NOVA_WIN_TITLE_MAX; k++){
        char c = title ? title[k] : 0;
        if(!c) break;
        wins[i].baslik[k] = c;
      }
      wins[i].baslik[k] = 0;
      if(odak < 0) odak = i;
      return i;
    }
  }
  return -1;
}

void nova_win_close(int id){
  int i;
  if(id < 0 || id >= NOVA_WIN_MAX) return;
  if(!wins[id].acik) return;
  wins[id].acik = 0;
  if(odak == id){
    odak = -1;
    for(i = 0; i < NOVA_WIN_MAX; i++){
      if(wins[i].acik){ odak = i; break; }
    }
  }
}

void nova_win_focus(int id){
  if(id < 0 || id >= NOVA_WIN_MAX) return;
  if(!wins[id].acik) return;
  odak = id;
}

int nova_win_focused(void){ return odak; }

int nova_win_count(void){
  int i, n = 0;
  for(i = 0; i < NOVA_WIN_MAX; i++) if(wins[i].acik) n++;
  return n;
}

/* Yeni satir: bos yer varsa sona eklenir, yoksa en eski duser (kaydirma). */
static void win_newline(struct nova_win *wn){
  if(wn->sayi < NOVA_WIN_ROWS){
    int li = (wn->ilk + wn->sayi) % NOVA_WIN_ROWS;
    wn->uzun[li] = 0;
    wn->sayi++;
  }else{
    wn->ilk = (uint8_t)((wn->ilk + 1) % NOVA_WIN_ROWS);
    wn->uzun[(wn->ilk + wn->sayi - 1) % NOVA_WIN_ROWS] = 0;
  }
}

void nova_win_put(int id, char c){
  struct nova_win *wn;
  int li;
  if(id < 0 || id >= NOVA_WIN_MAX) return;
  wn = &wins[id];
  if(!wn->acik) return;
  if(c == '\r') return;
  if(c == '\n'){ win_newline(wn); return; }
  if(c == 8 || c == 127){  /* geri-al: satir ici siler */
    if(wn->sayi == 0) return;
    li = (wn->ilk + wn->sayi - 1) % NOVA_WIN_ROWS;
    if(wn->uzun[li] > 0) wn->uzun[li]--;
    return;
  }
  if(c == '\t') c = ' ';
  else if(c < 32 || c > 126) c = '.';
  if(wn->sayi == 0) win_newline(wn);
  li = (wn->ilk + wn->sayi - 1) % NOVA_WIN_ROWS;
  if(wn->uzun[li] >= NOVA_WIN_COLS){
    win_newline(wn);
    li = (wn->ilk + wn->sayi - 1) % NOVA_WIN_ROWS;
  }
  wn->metin[li * NOVA_WIN_COLS + wn->uzun[li]] = c;
  wn->uzun[li]++;
}

void nova_win_write(int id, const char *s){
  int i;
  if(!s) return;
  for(i = 0; i < 512 && s[i]; i++) nova_win_put(id, s[i]);  /* tek cagri tavani */
}

void nova_win_clear(int id){
  struct nova_win *wn;
  int k;
  if(id < 0 || id >= NOVA_WIN_MAX) return;
  wn = &wins[id];
  if(!wn->acik) return;
  wn->ilk = 0;
  wn->sayi = 0;
  for(k = 0; k < NOVA_WIN_ROWS; k++) wn->uzun[k] = 0;
}

void nova_win_draw(void){
  nova_console_clear();
  nova_win_draw_over();
}

void nova_win_draw_over(void){
  int i;
  for(i = 0; i < NOVA_WIN_MAX; i++){
    if(!wins[i].acik) continue;
    if(i == odak){
      /* Odak rozeti: baslik + " *" (tavan disiplini korunur). */
      char b[NOVA_WIN_TITLE_MAX + 3];
      int k = 0;
      while(wins[i].baslik[k] && k < NOVA_WIN_TITLE_MAX){ b[k] = wins[i].baslik[k]; k++; }
      if(k + 2 < NOVA_WIN_TITLE_MAX + 3){ b[k++] = ' '; b[k++] = '*'; }
      b[k] = 0;
      nova_console_frame_text(wins[i].x, wins[i].y, wins[i].w, wins[i].h, b,
        wins[i].metin, wins[i].uzun, NOVA_WIN_COLS, NOVA_WIN_ROWS,
        wins[i].ilk, wins[i].sayi);
    }else{
      nova_console_frame_text(wins[i].x, wins[i].y, wins[i].w, wins[i].h,
        wins[i].baslik, wins[i].metin, wins[i].uzun,
        NOVA_WIN_COLS, NOVA_WIN_ROWS, wins[i].ilk, wins[i].sayi);
    }
  }
}

int nova_win_route(char c){
  if(odak < 0 || odak >= NOVA_WIN_MAX) return 0;
  if(!wins[odak].acik) return 0;
  nova_win_put(odak, c);  /* v11.3: tus odakli pencerenin tamponuna islenir */
  return 1;
}
