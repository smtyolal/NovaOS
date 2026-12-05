/* NovaOS masaustu uygulamasi: her kare bastan cizilir (durum tutulmaz).
   Menu: 4 uygulama (kabuk/durum/saat/fare). Secim: 1-4, fare X konumu veya
   Tab; Enter/sol-tik acar. Icerik: tek nova_win penceresi (6x40 halka). */
#include "nova_desk.h"
#include "nova_console.h"
#include "nova_win.h"
#include "nova_mouse.h"

int kbd_has(void);
char kbd_get(void);
uint32_t pit_get_ticks(void);
unsigned heap_free_bytes(void);
uint32_t sched_switches(void);

static const char *uyg[4] = {"kabuk", "durum", "saat", "fare"};

/* Ust cubuk: ad + saniye + fare durumu (tek satir, kirpmali). */
static void cubuk_ciz(int fare_var, int fx){
  int i;
  uint32_t sn = pit_get_ticks() / 100u;
  nova_console_write("NovaOS v1.0 | ");
  nova_console_write_u32(sn);
  nova_console_write("sn | ");
  if(fare_var){ nova_console_write("fare("); nova_console_write_u32((unsigned)fx); nova_console_write(") "); }
  else nova_console_write("klavye ");
  nova_console_write("[q=cikis]");
  for(i = 0; i < 2; i++) nova_console_put('\n');
}

static void menu_ciz(int vurgu){
  int i;
  for(i = 0; i < 4; i++){
    if(i == vurgu) nova_console_write("> ");
    else nova_console_write("  ");
    nova_console_write_u32((unsigned)(i + 1));
    nova_console_write(":");
    nova_console_write(uyg[i]);
    nova_console_write("  ");
  }
  nova_console_put('\n');
}

/* Mini-kabuk: masaustu ici hafif komut (agir kabuk degil, 4 komut). */
static void mini_kabuk(int icerik){
  char satir[40];
  int n = 0, acik = 1;
  nova_win_write(icerik, "mini-kabuk (yardim/ver/saat/cikis)\n");
  nova_win_draw();
  while(acik){
    /* tek satir oku */
    n = 0;
    while(1){
      char c = 0;
      int var = 0;
      while(!var){
        while(!kbd_has()){
          int dx, dy, b;
          __asm__ volatile("hlt");  /* mesgul dongu YOK: kesme bekle */
          if(nova_mouse_present() && nova_mouse_poll(&dx, &dy, &b) == 0){ (void)dx; (void)dy; (void)b; }
        }
        c = kbd_get();
        var = 1;
      }
      if(c == '\n' || c == '\r') break;
      if(c == 8){ if(n > 0){ n--; nova_win_put(icerik, (char)8); nova_win_draw(); } continue; }
      if((unsigned char)c >= 32 && n < 39){ satir[n++] = c; nova_win_put(icerik, c); nova_win_draw(); }
    }
    satir[n] = 0;
    nova_win_put(icerik, '\n');
    if(satir[0] == 0){ nova_win_draw(); continue; }
    {
      int eq = 1, k = 0;
      const char *b = "cikis";
      while(satir[k] && b[k]){ if(satir[k] != b[k]) eq = 0; k++; }
      if(eq && satir[k] == 0 && b[k] == 0) acik = 0;
      else{
        int eq2 = 1; k = 0; b = "ver";
        while(satir[k] && b[k]){ if(satir[k] != b[k]) eq2 = 0; k++; }
        if(eq2 && satir[k] == 0 && b[k] == 0)
          nova_win_write(icerik, "NovaOS v1.0 masaustu kabugu\n");
        else{
          int eq3 = 1; k = 0; b = "saat";
          while(satir[k] && b[k]){ if(satir[k] != b[k]) eq3 = 0; k++; }
          if(eq3 && satir[k] == 0 && b[k] == 0){
            nova_win_write(icerik, "saat: ");
            {
              char tmp[12];
              uint32_t sn = pit_get_ticks() / 100u;
              int p = 0, d[10], nd = 0, t;
              if(sn == 0) tmp[p++] = '0';
              else{
                t = (int)sn;
                while(t > 0 && nd < 10){ d[nd++] = t % 10; t /= 10; }
                while(nd > 0 && p < 11) tmp[p++] = (char)('0' + d[--nd]);
              }
              tmp[p++] = 's'; tmp[p++] = 'n'; tmp[p] = 0;
              nova_win_write(icerik, tmp);
              nova_win_write(icerik, "\n");
            }
          }
          else{
            int eq4 = 1; k = 0; b = "yardim";
            while(satir[k] && b[k]){ if(satir[k] != b[k]) eq4 = 0; k++; }
            if(eq4 && satir[k] == 0 && b[k] == 0)
              nova_win_write(icerik, "yardim/ver/saat/cikis\n");
            else nova_win_write(icerik, "bilinmiyor (yardim yaz)\n");
          }
        }
      }
    }
    nova_win_draw();
  }
}

static void durum_yaz(int icerik){
  nova_win_write(icerik, "NovaOS durum\n");
  nova_win_write(icerik, "cekirdek v1.0 | heap=");
  {
    char tmp[12];
    unsigned v = heap_free_bytes();
    int p = 0, d[10], nd = 0, t = (int)v;
    if(v == 0) tmp[p++] = '0';
    else{
      while(t > 0 && nd < 10){ d[nd++] = t % 10; t /= 10; }
      while(nd > 0 && p < 11) tmp[p++] = (char)('0' + d[--nd]);
    }
    tmp[p] = 0;
    nova_win_write(icerik, tmp);
  }
  nova_win_write(icerik, " switch=");
  {
    char tmp[12];
    uint32_t v = sched_switches();
    int p = 0, d[10], nd = 0;
    if(v == 0) tmp[p++] = '0';
    else{
      uint32_t t = v;
      while(t > 0 && nd < 10){ d[nd++] = (int)(t % 10u); t /= 10u; }
      while(nd > 0 && p < 11) tmp[p++] = (char)('0' + d[--nd]);
    }
    tmp[p] = 0;
    nova_win_write(icerik, tmp);
    nova_win_write(icerik, "\n");
  }
}

int nova_desk_run(void){
  int icerik, vurgu = 0, fx = 0, btn_once = 0;
  uint32_t son_ciz = 0xFFFFFFFFu;  /* saat degisince de yeniden cizilir */
  nova_mouse_init();  /* yoksa sessizce klavyeyle devam */
  nova_win_init();
  icerik = nova_win_open(0, 0, 40, 12, "masa");
  if(icerik < 0) return -1;
  nova_win_write(icerik, "NovaOS masaustu\n1-4 ile sec, Enter ile ac\n");
  for(;;){
    int degisti = 0;
    /* giris: fare once (vurgu), sonra klavye */
    if(nova_mouse_present()){
      int dx, dy, b;
      while(nova_mouse_poll(&dx, &dy, &b) == 0){
        fx += dx;
        if(fx < 0) fx = 0;
        if(fx > 39) fx = 39;
        vurgu = fx / 10;
        if(vurgu > 3) vurgu = 3;
        if((b & 1) && !btn_once){ btn_once = 1; degisti = 2; }
        if(!(b & 1)) btn_once = 0;
        degisti = degisti ? degisti : 1;
      }
    }
    while(kbd_has()){
      char c = kbd_get();
      degisti = 1;
      if(c == 'q' || c == 'Q') return 0;
      if(c >= '1' && c <= '4'){ vurgu = c - '1'; degisti = 2; }
      else if(c == '\t'){ vurgu = (vurgu + 1) % 4; }
      else if(c == '\n' || c == '\r') degisti = 2;
    }
    if(degisti == 2){
      if(vurgu == 0) mini_kabuk(icerik);
      else if(vurgu == 1){ durum_yaz(icerik); }
      else if(vurgu == 2){
        nova_win_write(icerik, "saat uygulamasi: ust cubuga bak\n");
      }else{
        if(nova_mouse_present()) nova_win_write(icerik, "fare VAR (oynat, tikla)\n");
        else nova_win_write(icerik, "fare YOK (klavye yeterli)\n");
      }
    }
    /* Degisiklik yoksa ve saniye ayniysa ekrana dokunma (titreme disiplini). */
    {
      uint32_t sn = pit_get_ticks() / 100u;
      if(degisti || sn != son_ciz){
        son_ciz = sn;
        nova_console_clear();
        cubuk_ciz(nova_mouse_present(), fx);
        menu_ciz(vurgu);
        /* pencere icerigi alta (temizlemeden ciz: cubuk/menu korunur) */
        nova_win_draw_over();
        nova_console_status("1-4 sec, Enter ac, q cik");
      }
    }
    /* kisa bekleme (mesgul dongu YOK: kesme bekle) */
    {
      uint32_t t0 = pit_get_ticks();
      while(pit_get_ticks() == t0){
        __asm__ volatile("hlt");
        if(kbd_has()) break;
        if(nova_mouse_present()){
          int dx, dy, b;
          if(nova_mouse_poll(&dx, &dy, &b) == 0) break;
        }
      }
    }
  }
}
