// NovaOS kurulum sihirbazi — gercekleme (Faz 14). Bkz. nova_setup.h.
// TEK ISO TASARIMI: yukleyici (loader_v2 stage2 girisi) 0x7C00'deki 40
// sektorluk kalibi 0x15000'e saklar (cekirdek/yigin/paging disi). Sihirbaz
// kaynagi RAM'den okur: ISO'dan acilista da HDD'den acilista da ayni kod
// calisir, ikinci kaynak disk GEREKMEZ. Hedef LBA0'a gomulu MBR yazilir
// (tools/embed_mbr.py ciktisi install_mbr.h — derleme sirasinda uretilir,
// tek kaynak disiplini: MBR mantigi yalnizca boot/mbr.asm'de yasar).
#include "nova_setup.h"
#include "install_mbr.h"
#include "nova_fb.h"
#include "nova_mouse.h"
#include "nova_console.h"
#include "../io.h"
#include "../ata.h"
#include "../keyboard.h"
#include "../pit.h"

/* Sayfalar: karsilama -> disk -> onay -> kopya -> bitti; hata -> durma. */
enum { SP_WELCOME, SP_DISK, SP_CONFIRM, SP_COPY, SP_DONE, SP_FAIL };

/* Kurulum kaynagi: yukleyicinin sakladigi kalip (40 sektor). */
#define SETUP_STASH 0x15000u
#define SETUP_SRC_SECTORS 144

typedef struct { int present; int image; } disk_t;

static int g_page;      /* o anki sayfa */
static int g_focus;     /* odaktaki dugme (sayfa ici sira) */
static int g_dst;       /* hedef surucu */
static int g_err;       /* SP_FAIL nedeni: 1=bellek goruntu yok, 2=hedef yok, 3+=kopya */
static int g_lba_bad;   /* kopya hatasinda sektor */
static int g_done;      /* kopyalanan sektor sayisi (ilerleme) */
static disk_t g_d[2];

/* --- kucuk yardimci: isaretsiz sayiyi dizgeye cevir (libc yok) --- */
static void u32_(unsigned v, char *o){
  char t[10]; int n=0, i;
  if(v==0){ o[0]='0'; o[1]=0; return; }
  while(v>0 && n<10){ t[n++]=(char)('0'+(v%10)); v/=10; }
  for(i=0;i<n;i++) o[i]=t[n-1-i];
  o[n]=0;
}
static void num_after(const char *pre, unsigned v, char *out){
  int i=0, j;
  char t[12];
  while(pre[i]){ out[i]=pre[i]; i++; }
  u32_(v, t);
  for(j=0;t[j];j++) out[i++]=t[j];
  out[i]=0;
}
static void reboot_now(void){
  int i;
  uint8_t s;
  for(i=0;i<1000;i++){ s=inb(0x64); if(!(s&0x02)) break; }
  outb(0x64, 0xFE);  /* klavye denetleyici sifirlama: BIOS bastan acar */
  for(;;) __asm__ volatile("hlt");
}

/* --- kesif: RAM kalibi gecerli mi? (yukleyici sakladi: NVL2/2LVN) --- */
static int stash_ok(void){
  uint8_t *p = (uint8_t*)SETUP_STASH;
  return p[0x200]=='N' && p[0x201]=='V' && p[0x202]=='L' && p[0x203]=='2' &&
         p[0xFFC]=='2' && p[0xFFD]=='L' && p[0xFFE]=='V' && p[0xFFF]=='N';
}
/* --- hedef kesif: takili disklerde NovaOS goruntusu var mi? --- */
static void probe_disk(int slave, disk_t *d){
  uint16_t id[256];
  uint16_t sec[256];  /* yigin: BSS sismez */
  uint8_t *b;
  d->present=0; d->image=0;
  if(ata_identify((uint8_t)slave, id)!=ATA_OK) return;
  d->present=1;
  if(ata_read_lba28_ex((uint8_t)slave, 0, 1, sec)!=ATA_OK) return;
  b=(uint8_t*)sec;
  if(b[510]!=0x55 || b[511]!=0xAA) return;
  if(ata_read_lba28_ex((uint8_t)slave, 2, 1, sec)!=ATA_OK) return;
  b=(uint8_t*)sec;
  if(b[0]!='N' || b[1]!='V' || b[2]!='L' || b[3]!='2') return;
  if(ata_read_lba28_ex((uint8_t)slave, 8, 1, sec)!=ATA_OK) return;
  b=(uint8_t*)sec;
  if(b[508]=='2' && b[509]=='L' && b[510]=='V' && b[511]=='N')
    d->image=1;
}
static void probe_all(void){
  probe_disk(0, &g_d[0]);
  probe_disk(1, &g_d[1]);
  g_dst=-1;
  if(!stash_ok()){ g_err=1; return; }              /* bellek goruntu yok */
  if(g_d[0].present && !g_d[0].image) g_dst=0;     /* once goruntusuz disk */
  else if(g_d[1].present && !g_d[1].image) g_dst=1;
  else if(g_d[0].present) g_dst=0;
  else if(g_d[1].present) g_dst=1;
  if(g_dst<0){ g_err=2; return; }                  /* hedef yok */
  g_err=0;
}
/* Disk sayfasinda hedef degistirme: takili diskler arasinda doner. */
static void cycle_target(void){
  int o = (g_dst==0) ? 1 : 0;
  if(g_d[o].present) g_dst=o;
}

/* --- kopya motoru: LBA0=gomulu MBR, LBA1..40=RAM kalibi; geri-oku-dogrula --- */
static int clone_all(void){
  uint8_t src[512];   /* yigin: BSS sismez */
  uint16_t back[256];
  uint8_t *st = (uint8_t*)SETUP_STASH;
  int lba, i;
  for(lba=0; lba<NOVA_SETUP_SECTORS; lba++){
    if(lba==0){
      for(i=0;i<512;i++) src[i]=INSTALL_MBR[i];
    }else{
      uint8_t *s = st + (lba-1)*512;
      for(i=0;i<512;i++) src[i]=s[i];
    }
    if(ata_write_lba28_ex((uint8_t)g_dst, (uint32_t)lba, 1, (uint16_t*)src)!=ATA_OK)
      { g_lba_bad=lba; return 3; }
    if(ata_read_lba28_ex((uint8_t)g_dst, (uint32_t)lba, 1, back)!=ATA_OK)
      { g_lba_bad=lba; return 4; }
    {
      uint8_t *v=(uint8_t*)back;
      for(i=0;i<512;i++) if(v[i]!=src[i]) { g_lba_bad=lba; return 5; }
    }
    g_done=lba+1;
  }
  return 0;
}
static void drain_keys(void){
  while(kbd_has()) (void)kbd_get();
}

/* ================= GRAFIK ONYUZ (320x200) ================= */
static int g_mouse;    /* 1=fare var */
static int g_mx, g_my, g_pbtn;

#define BTN_W 96
#define BTN_H 16
/* Dugme geometrisi: sayfada en fazla 2 dugme (sol/sag). */
static void btn_geom(int idx, int n, int *x, int *y){
  int cx0 = 160 - (n*BTN_W + (n-1)*16)/2;
  *x = cx0 + idx*(BTN_W+16);
  *y = 168;
}
static int hit_btn(int idx, int n, int px, int py){
  int x, y;
  btn_geom(idx, n, &x, &y);
  return px>=x && px<x+BTN_W && py>=y && py<y+BTN_H;
}
static void draw_frame(void){
  nova_fb_clear(1);
  nova_fb_rect(0, 0, 320, 14, 15);
  nova_fb_text(2, 0, "NovaOS Kurulum", 0);
  nova_fb_rect(0, 186, 320, 14, 0);
  nova_fb_text(1, 23, "Enter=ileri  v=geri  q=cikis", 7);
}
static void draw_dialog(const char *title){
  nova_fb_rect(30, 30, 260, 128, 7);
  nova_fb_rect(30, 30, 260, 2, 0);
  nova_fb_rect(30, 156, 260, 2, 0);
  nova_fb_rect(30, 30, 2, 128, 0);
  nova_fb_rect(288, 30, 2, 128, 0);
  nova_fb_rect(34, 34, 252, 12, 1);
  nova_fb_text(5, 4, (char*)title, 15);
}
static void draw_btn(int idx, int n, const char *label, int focused){
  int x, y;
  btn_geom(idx, n, &x, &y);
  nova_fb_rect(x, y, BTN_W, BTN_H, focused?15:8);
  nova_fb_rect(x, y, BTN_W, 1, 0);
  nova_fb_rect(x, y+BTN_H-1, BTN_W, 1, 0);
  nova_fb_rect(x, y, 1, BTN_W, 0);
  nova_fb_rect(x+BTN_W-1, y, 1, BTN_W, 0);
  nova_fb_text((x+4)/8, (y+4)/8, (char*)label, focused?15:0);
}
static void draw_text_lines(const char **ln, int n, int row0){
  int i;
  for(i=0;i<n;i++) nova_fb_text(5, row0+i, (char*)ln[i], 0);
}
static void draw_progress(int pct){
  int w;
  if(pct<0) pct=0; if(pct>100) pct=100;
  nova_fb_rect(46, 120, 228, 14, 0);
  nova_fb_rect(48, 122, 224, 10, 8);
  w = (224*pct)/100;
  if(w>0) nova_fb_rect(48, 122, w, 10, 2);
}
static void draw_cursor(void){
  int i;
  if(!g_mouse) return;
  for(i=-3;i<=3;i++){
    if(g_mx+i>=0 && g_mx+i<320) nova_fb_px(g_mx+i, g_my, 4);
    if(g_my+i>=0 && g_my+i<200) nova_fb_px(g_mx, g_my+i, 4);
  }
}
static void drive_line(int s, char *o){
  int i=0; const char *t;
  o[i++]='d'; o[i++]=(char)('0'+s); o[i++]=':'; o[i++]=' ';
  if(!g_d[s].present){ t="YOK"; while(*t) o[i++]=*t++; }
  else{
    t = g_d[s].image ? "NovaOS goruntu" : "bos/bilinmez";
    while(*t) o[i++]=*t++;
    o[i++]=' ';
    if(s==g_dst){ t="[HEDEF]"; while(*t) o[i++]=*t++; }
  }
  o[i]=0;
}
static void draw_page_fb(void){
  static char l0[48], l1[48];
  const char *ln[6];
  int pct;
  draw_frame();
  if(g_page==SP_WELCOME){
    draw_dialog("Hos geldin");
    ln[0]="Tek ISO'dan kurulum: RAM'deki kalip"; ln[1]="hedef diske yazilacak.";
    ln[2]="Devam etmek icin SIMDI KUR'a bas.";
    draw_text_lines(ln, 3, 7);
    draw_btn(0, 2, "SIMDI KUR", g_focus==0);
    draw_btn(1, 2, "Kapat", g_focus==1);
  }else if(g_page==SP_DISK){
    draw_dialog("Disk sec");
    drive_line(0, l0); drive_line(1, l1);
    ln[0]=l0; ln[1]=l1;
    ln[2]=""; ln[3]="Hedefteki TUM veriler silinecek.";
    ln[4]="w: hedef diski degistir";
    draw_text_lines(ln, 5, 7);
    draw_btn(0, 2, "Ileri", g_focus==0);
    draw_btn(1, 2, "Geri", g_focus==1);
  }else if(g_page==SP_CONFIRM){
    draw_dialog("Onay");
    num_after("Hedef disk", (unsigned)g_dst, l0);
    ln[0]="RAM kalip -> hedef kopyalanacak:";
    ln[1]=l0;
    ln[2]="41 sektor (MBR + kalip). Emin misin?";
    draw_text_lines(ln, 3, 7);
    draw_btn(0, 2, "KUR", g_focus==0);
    draw_btn(1, 2, "Vazgec", g_focus==1);
  }else if(g_page==SP_COPY){
    draw_dialog("Kopyalaniyor");
    pct = (g_done*100)/NOVA_SETUP_SECTORS;
    num_after("%", (unsigned)pct, l0);
    ln[0]="Lutfen bekle, kopya bolunmez."; ln[1]=l0;
    draw_text_lines(ln, 2, 7);
    draw_progress(pct);
  }else if(g_page==SP_DONE){
    draw_dialog("Bitti");
    ln[0]="Kurulum tamamlandi."; ln[1]="";
    ln[2]="Hedef diski birinci siraya alip ac.";
    draw_text_lines(ln, 3, 7);
    draw_btn(0, 2, "Yeniden baslat", g_focus==0);
    draw_btn(1, 2, "Kabuga don", g_focus==1);
  }else{
    draw_dialog("Durduruldu");
    if(g_err==1) ln[0]="Bellek goruntu yok: yeniden baslat.";
    else if(g_err==2) ln[0]="Hedef disk yok: disk tak.";
    else { num_after("Kopya hatasi, sektor: ", (unsigned)g_lba_bad, l0); ln[0]=l0; }
    ln[1]="";
    draw_text_lines(ln, 2, 7);
    draw_btn(0, 1, "Kapat", g_focus==0);
  }
  draw_cursor();
}
/* Dugme sayisi sayfa basina (KOPYA'da dugme yok — kopya bolunmez). */
static int page_btns(void){
  if(g_page==SP_COPY) return 0;
  if(g_page==SP_FAIL) return 1;
  return 2;
}
/* Odaktaki dugmeyi islet. Donus: 1=kabuga cikis istegi, 0=devam. */
static int fire_focused(void){
  if(g_page==SP_WELCOME){
    if(g_focus==0){
      probe_all();
      g_page = g_err ? SP_FAIL : SP_DISK;
      g_focus=0;
    }else return 1;
  }else if(g_page==SP_DISK){
    if(g_focus==0){ g_page=SP_CONFIRM; }
    else{ g_page=SP_WELCOME; }
    g_focus=0;
  }else if(g_page==SP_CONFIRM){
    if(g_focus==0){
      int r;
      g_page=SP_COPY; g_done=0; draw_page_fb();
      r = clone_all();
      g_err = (r==0) ? 0 : 10+r;
      drain_keys();
      g_page = (r==0) ? SP_DONE : SP_FAIL;
      g_focus=0;
    }else{ g_page=SP_DISK; g_focus=0; }
  }else if(g_page==SP_DONE){
    if(g_focus==0) reboot_now();
    else return 1;
  }else if(g_page==SP_FAIL){
    return 1;
  }
  return 0;
}
static int fb_key(char c){
  int n = page_btns();
  if(c=='q' || c=='Q') return 1;
  if(g_page==SP_COPY) return 0;
  if(c=='\n' || c=='\r') return fire_focused();
  if(c=='v' || c=='V'){
    if(g_page==SP_DISK) g_page=SP_WELCOME;
    else if(g_page==SP_CONFIRM) g_page=SP_DISK;
    else if(g_page!=SP_WELCOME) g_page=SP_WELCOME;
    g_focus=0;
    return 0;
  }
  if(c=='\t' || c==' '){ if(n>1) g_focus=(g_focus+1)%n; return 0; }
  if((c=='w'||c=='W') && g_page==SP_DISK){ cycle_target(); return 0; }
  return 0;
}
static int fb_click(int px, int py){
  int n = page_btns(), i;
  if(g_page==SP_COPY) return 0;
  for(i=0;i<n;i++) if(hit_btn(i, n, px, py)){ g_focus=i; return fire_focused(); }
  return 0;
}
static int fb_run(void){
  int dx, dy, b, out=0, acted;
  g_page=SP_WELCOME; g_focus=0; g_mx=160; g_my=100; g_pbtn=0;
  draw_page_fb();
  for(;;){
    acted=0;
    while(kbd_has()){
      char c=kbd_get();
      int bp=g_page, bf=g_focus;
      if(fb_key(c)) out=1;
      if(out || g_page!=bp || g_focus!=bf) acted=1;
    }
    if(out) return 1;
    if(g_mouse && nova_mouse_poll(&dx, &dy, &b)==0){
      if(dx!=0 || dy!=0) acted=1;
      g_mx+=dx; g_my-=dy;
      if(g_mx<0) g_mx=0; if(g_mx>319) g_mx=319;
      if(g_my<0) g_my=0; if(g_my>199) g_my=199;
      if((b&1) && !(g_pbtn&1)){
        int bp=g_page;
        if(fb_click(g_mx, g_my)) out=1;
        if(out || g_page!=bp) acted=1;
      }
      g_pbtn=b;
    }
    if(out) return 1;
    if(acted) draw_page_fb();
    if(!g_mouse) __asm__ volatile("hlt");
    else { int i; for(i=0;i<20000;i++) __asm__ volatile("nop"); }
  }
}

/* ================= METIN ONYUZ (yedek) ================= */
static char con_key(void){
  while(!kbd_has()) __asm__ volatile("hlt");
  return kbd_get();
}
static int con_run(void){
  char c, l0[48], l1[48];
  int r, pct;
  nova_console_clear();
  nova_console_header("NovaOS Kurulum (metin kipi)");
  nova_console_write("Tek ISO: RAM kalip -> hedef disk. SIMDI KUR: Enter | Kapat: q\n");
  c=con_key();
  if(c=='q'||c=='Q') return 1;
  probe_all();
  if(g_err==1){ nova_console_write("Bellek goruntu yok: yeniden baslat.\n"); (void)con_key(); return -1; }
  if(g_err==2){ nova_console_write("Hedef disk yok: disk tak.\n"); (void)con_key(); return -1; }
  drive_line(0, l0); drive_line(1, l1);
  nova_console_write(l0); nova_console_put('\n');
  nova_console_write(l1); nova_console_put('\n');
  nova_console_write("Hedefteki TUM veriler silinecek. Kur: E | Geri: v\n");
  c=con_key();
  if(c!='E'&&c!='e') return 1;
  nova_console_write("Kopyalaniyor...\n");
  r=clone_all();
  pct=(g_done*100)/NOVA_SETUP_SECTORS;
  nova_console_write("ilerleme %"); nova_console_write_u32((unsigned)pct); nova_console_put('\n');
  if(r!=0){
    nova_console_write("Kopya hatasi, sektor: ");
    nova_console_write_u32((unsigned)g_lba_bad); nova_console_put('\n');
    (void)con_key(); return -1;
  }
  nova_console_write("Kurulum tamamlandi. Yeniden baslat: r | Kabuk: q\n");
  c=con_key();
  if(c=='r'||c=='R') reboot_now();
  return 0;
}

/* ================= GIRIS ================= */
int nova_setup_run(void){
  int r;
  g_err=0; g_done=0; g_lba_bad=-1;
  if(nova_fb_init()==0 && nova_fb_mode13()==0){
    g_mouse = (nova_mouse_init()==0);
    r = fb_run();          /* 1=kabuga don istegi */
    nova_fb_mode03();
    nova_console_clear();
    if(r==1){
      if(g_page==SP_DONE) return 0;  /* kuruldu, kabuga donuldu */
      if(g_err!=0) return -1;        /* bellek/hedef/kopya hatasi */
      return 1;                      /* vazgecme/kapatma */
    }
    return -1;
  }
  r = con_run();
  nova_console_clear();
  return r;
}
