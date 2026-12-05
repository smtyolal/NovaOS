/* NovaOS cekirdek v1.0 — scheduler + VFS/yazma/yol + NovaFS + konsol/pencere/masaustu + fb + syscall + ELF/cok-gorevli-ring3 + PCI */
#include <stdint.h>
#include "fat.h"
#include "ata.h"
#include "serial.h"
#include "gdt.h"
#include "syscall.h"
#include "elf.h"
#include "user.h"
#include "fs/nova_vfs.h"
#include "fs/nova_fatwr.h"
#include "fs/nova_path.h"
#include "fs/nova_novafs.h"
#include "ui/nova_console.h"
#include "ui/nova_win.h"
#include "ui/nova_fb.h"
#include "ui/nova_mouse.h"
#include "ui/nova_desk.h"
#include "ui/nova_setup.h"
#include "drv/nova_pci.h"
#include "lib/nova_string.h"
void idt_init(void); void pic_remap(void);
void pit_init(uint32_t hz); uint32_t pit_get_ticks(void);
void keyboard_init(void); int kbd_has(void); char kbd_get(void); int kbd_storm_active(void);
void paging_init(void); void paging_lock_code(void); void paging_map_user(uint32_t, uint32_t); int paging_active(void); uint32_t paging_pt_entry(unsigned);
void heap_init(void); int heap_check(void); unsigned heap_free_bytes(void); unsigned heap_corruptions(void);
void sched_init(void);
int thread_create(void (*)(void*), void*, uint8_t, uint32_t);
void sched_tick(void); int sched_selfcheck(void); uint32_t sched_switches(void);
int thread_cancelled(void);
int selftest_run(void); const char *selftest_name(int);
static inline void cli(void){ __asm__ volatile("cli"); }
static inline void sti(void){ __asm__ volatile("sti"); }
static inline void hlt(void){ __asm__ volatile("hlt"); }
static inline uint32_t get_esp(void){ uint32_t e; __asm__ volatile("mov %%esp,%0":"=r"(e)); return e; }
static volatile uint32_t boot_canary = 0xC0DEF00Du;
static volatile uint32_t work = 0;
static void worker(void *a){
  (void)a;
  for(;;){
    for(volatile unsigned i=0;i<20000u;i++) work++;
    if(thread_cancelled()) break;
  }
}
void isr_fault(void){
  nova_console_write("\n*** CPU HATASI. Sistem durduruldu.\n");
  for(;;){ cli(); hlt(); }
}
void panic(const char*msg){
  nova_console_write("\n*** KERNEL PANIC [");
  nova_console_write(msg);
  nova_console_write("] ***\n");
  for(;;){ cli(); hlt(); }
}
/* Faz 6.3 mini-shell: satir tamponlu, tasmaya kapali (128B, fazlasi dusurulur) */
static char linebuf[128];
static unsigned linelen=0;
static uint16_t secbuf[256];   /* 512B disk sektoru */
/* v0.9.1: dize karsilastirma tek kaynagi kernel/lib/nova_string.c (asagida
   nova_streq/nova_strstart kullanilir; buradaki ikizler silindi). */
/* v0.6.4: FAT tablosu BSS degil, sabit 0x30000'de (16KB) — 15872B imaj siniri icin sart */
#define FATBUF ((uint8_t*)0x30000u)
static uint8_t *fatbuf = FATBUF;  /* <=32 sektor */
/* v10.2: dosya erisimi yalnizca nova_vfs uzerinden; ikiz kaynaklar silindi. */
static void cmd_disk(void){
  int det = ata_detect_primary();
  nova_console_write("\nATA: master="); nova_console_write((det&1)?"VAR":"yok");
  nova_console_write(" slave="); nova_console_write((det&2)?"VAR":"yok");
  if(!det){ nova_console_write(" (sanal disk takili degilse normal)\n"); return; }
  int r = ata_read_lba28(0, 1, secbuf);
  nova_console_write(" LBA0="); nova_console_write(ata_err_name(r)); nova_console_write("\n");
  if(r!=0) return;
  uint8_t *b=(uint8_t*)secbuf;
  int m = mbr_check(b);
  nova_console_write("MBR: "); nova_console_write(m==0?"55AA OK":"IMZA YOK (ham NovaOS imaji ise normal)");
  nova_console_write("\n");
  if(m!=0) return;
  struct mbr_part p[4]; mbr_parse(b, p);
  nova_console_write("bolum tipleri: ");
  for(int i=0;i<4;i++){ nova_console_write_u32(p[i].type); nova_console_put(i<3?',':'\n'); }
  nova_vfs_t dv;
  int f = nova_vfs_mount(&dv, (uint8_t*)secbuf);
  nova_console_write("FAT: "); nova_console_write(nova_vfs_err_name(f));
  if(f==NOVA_VFS_OK){ nova_console_write(" tip="); nova_console_write_u32(dv.vol.type); nova_console_write(" kume="); nova_console_write_u32(dv.vol.clusters); nova_console_put('\n'); }
  else nova_console_write(" (ham NovaOS imaji ise normal)\n");
}
static void cmd_ls(const char *arg){
  while(*arg==' ') arg++;
  if(!*arg){
    nova_vfs_t lv;
    nova_vfs_file_t dents[64];   /* yigin: 1280B gecici, BSS sismez */
    int m = nova_vfs_mount(&lv, (uint8_t*)secbuf);
    if(m!=NOVA_VFS_OK){ nova_console_write("\nls: volum yok ("); nova_console_write(nova_vfs_err_name(m)); nova_console_write(")\n"); return; }
    nova_console_write("\n--- kok dizin ---\n");
    {
      int n=0, r = nova_vfs_list(&lv, (uint8_t*)secbuf, dents, 64, &n);
      if(r!=NOVA_VFS_OK){ nova_console_write("okuma hatasi ("); nova_console_write(nova_vfs_err_name(r)); nova_console_write(")\n"); return; }
      for(int i=0;i<n;i++){
        nova_console_write(dents[i].attr&0x10?"[D] ":"    ");
        nova_console_write(dents[i].name);
        if(!(dents[i].attr&0x10)){ nova_console_write(" "); nova_console_write_u32(dents[i].size); }
        nova_console_put('\n');
      }
      if(n==0) nova_console_write("(bos)\n");
    }
    return;
  }
  /* Faz 10.4: yollu listeleme (alt dizin dahil) */
  {
    nova_vfs_t lv;
    nova_vfs_file_t dents[64];
    int m = nova_vfs_mount(&lv, (uint8_t*)secbuf);
    if(m!=NOVA_VFS_OK){ nova_console_write("\nls: volum yok ("); nova_console_write(nova_vfs_err_name(m)); nova_console_write(")\n"); return; }
    {
      int n=0, r = nova_path_list(&lv, (uint8_t*)secbuf, fatbuf, 32, arg, dents, 64, &n);
      if(r==NOVA_PATH_ERR_ESCAPE){ nova_console_write("\nls: kokten kacis yok\n"); return; }
      if(r==NOVA_PATH_ERR_NOTDIR){ nova_console_write("\nls: dizin degil\n"); return; }
      if(r!=NOVA_VFS_OK){ nova_console_write("\nls: hata ("); nova_console_write(nova_path_err_name(r)); nova_console_write(")\n"); return; }
      nova_console_write("\n--- ");
      nova_console_write(arg);
      nova_console_write(" ---\n");
      for(int i=0;i<n;i++){
        nova_console_write(dents[i].attr&0x10?"[D] ":"    ");
        nova_console_write(dents[i].name);
        if(!(dents[i].attr&0x10)){ nova_console_write(" "); nova_console_write_u32(dents[i].size); }
        nova_console_put('\n');
      }
      if(n==0) nova_console_write("(bos)\n");
    }
  }
}
/* cat yazdirma disiplini (SYS_WRITE ile ayni: kontrol-disi -> '.', NUL -> ' ') */
static void cat_sink(const uint8_t *d, uint32_t n, void *ctx){
  (void)ctx;
  for(uint32_t i=0;i<n;i++){ char c=(char)d[i]; if(c=='\n'||c=='\r'||c=='\t'||(c>=32&&c<127)) nova_console_put(c); else if(c==0) nova_console_put(' '); else nova_console_put('.'); }
}
static void cmd_cat(const char *arg){
  int yol = 0;
  while(*arg==' ') arg++;
  if(!*arg){ nova_console_write("\nkullanim: cat DOSYA.TXT | ac /DERGI/NOT.TXT\n"); return; }
  for(int i=0;arg[i];i++) if(arg[i]=='/') yol=1;
  if(yol){
    /* Faz 10.4: yollu okuma (alt dizin dahil, kip-disi ayni disiplin) */
    nova_vfs_t cv;
    int m = nova_vfs_mount(&cv, (uint8_t*)secbuf);
    if(m!=NOVA_VFS_OK){ nova_console_write("\ncat: volum yok ("); nova_console_write(nova_vfs_err_name(m)); nova_console_write(")\n"); return; }
    nova_console_put('\n');
    {
      uint32_t got=0;
      int r = nova_path_read_stream(&cv, (uint8_t*)secbuf, fatbuf, 32, arg, cat_sink, 0, &got);
      if(r==NOVA_VFS_ERR_NOTFOUND){ nova_console_write("\ncat: bulunamadi\n"); return; }
      if(r==NOVA_PATH_ERR_ESCAPE){ nova_console_write("\ncat: kokten kacis yok\n"); return; }
      if(r!=NOVA_VFS_OK){ nova_console_write("\ncat: hata ("); nova_console_write(nova_path_err_name(r)); nova_console_write(")\n"); return; }
    }
    nova_console_put('\n');
    return;
  }
  /* isim sinirlari: 12+1, tasmaya kapali */
  char name[16]; int ni=0;
  for(int i=0;arg[i]&&ni<15;i++){ char c=arg[i]; if(c>='a'&&c<='z') c-=32; name[ni++]=c; }
  name[ni]=0;
  nova_vfs_t cv;
  int m = nova_vfs_mount(&cv, (uint8_t*)secbuf);
  if(m!=NOVA_VFS_OK){ nova_console_write("\ncat: volum yok ("); nova_console_write(nova_vfs_err_name(m)); nova_console_write(")\n"); return; }
  {
    nova_vfs_file_t f;
    int s = nova_vfs_stat(&cv, (uint8_t*)secbuf, name, &f);
    if(s==NOVA_VFS_ERR_NOTFOUND){ nova_console_write("\ncat: bulunamadi\n"); return; }
    if(s!=NOVA_VFS_OK){ nova_console_write("\ncat: hata ("); nova_console_write(nova_vfs_err_name(s)); nova_console_write(")\n"); return; }
    if(f.attr&0x10){ nova_console_write("\ncat: dizin\n"); return; }
    if(f.size==0){ nova_console_write("\n(bos dosya)\n"); return; }
    nova_console_put('\n');
    {
      uint32_t got=0;
      int r = nova_vfs_read_stream(&cv, (uint8_t*)secbuf, fatbuf, 32, name, cat_sink, 0, &got);
      if(r!=NOVA_VFS_OK){ nova_console_write("\ncat: hata ("); nova_console_write(nova_vfs_err_name(r)); nova_console_write(")\n"); return; }
    }
    nova_console_put('\n');
  }
}
/* Faz 10.3: kok dizine tek dosya yaz (veri->FAT->dizin sirasi fatwr.c'de).
   Kullanim: yaz AD.EXT metin... (icerik satirin geri kalani, en cok 8KB) */
static void cmd_yaz(const char *arg){
  char name[16];
  int ni=0;
  uint32_t uzun=0;
  while(*arg==' ') arg++;
  while(arg[ni] && arg[ni]!=' ' && ni<15){ char c=arg[ni]; if(c>='a'&&c<='z') c-=32; name[ni]=c; ni++; }
  name[ni]=0;
  if(arg[ni] && arg[ni]!=' '){ nova_console_write("\nyaz: ad cok uzun (8.3)\n"); return; }
  if(ni==0){ nova_console_write("\nkullanim: yaz AD.EXT metin...\n"); return; }
  arg+=ni;
  while(*arg==' ') arg++;
  while(arg[uzun] && uzun<8192) uzun++;
  {
    nova_vfs_t wv;
    int m = nova_vfs_mount(&wv, (uint8_t*)secbuf);
    if(m!=NOVA_VFS_OK){ nova_console_write("\nyaz: volum yok ("); nova_console_write(nova_vfs_err_name(m)); nova_console_write(")\n"); return; }
    {
      int r = nova_fatwr_write(&wv, (uint8_t*)secbuf, fatbuf, 32, name, (const uint8_t*)arg, uzun);
      nova_console_write("\nyaz: ");
      nova_console_write(nova_fatwr_err_name(r));
      nova_console_put('\n');
    }
  }
}
/* Faz 10.4 kisayolu: ac = yollu cat (cat icinde de ayni dal var). */
static void cmd_ac(const char *arg){
  while(*arg==' ') arg++;
  if(!*arg){ nova_console_write("\nkullanim: ac /DERGI/NOT.TXT\n"); return; }
  cmd_cat(arg);
}
/* Faz 11: NovaFS volum tara (LBA 1..64) + ilk bulunanin kokunu listele. */
static void cmd_novafs(void){
  nova_novafs_t nv;
  uint32_t lba;
  for(lba=1; lba<=64; lba++){
    if(nova_novafs_mount(&nv, (uint8_t*)secbuf, lba)==NOVA_NOVAFS_OK) break;
  }
  if(lba>64){ nova_console_write("\nnovafs: volum bulunamadi (LBA 1..64 tarandi)\n"); return; }
  nova_console_write("\nnovafs LBA=");
  nova_console_write_u32(lba);
  nova_console_write(" girdi=");
  nova_console_write_u32(nv.count);
  nova_console_write("\n--- novafs kok ---\n");
  {
    nova_novafs_file_t dents[64];
    int n=0, r = nova_novafs_list(&nv, (uint8_t*)secbuf, dents, 64, &n);
    if(r!=NOVA_NOVAFS_OK){ nova_console_write("okuma hatasi ("); nova_console_write(nova_novafs_err_name(r)); nova_console_write(")\n"); return; }
    for(int i=0;i<n;i++){
      nova_console_write("    ");
      nova_console_write(dents[i].name);
      nova_console_write(" ");
      nova_console_write_u32(dents[i].size);
      nova_console_put('\n');
    }
    if(n==0) nova_console_write("(bos)\n");
  }
}
/* Faz 7.3: 3 gorevi dogur + yalitilmis sirayla kostur. */
static void cmd_gorev(void){
  static const uint8_t m0[9]={'G','O','R','E','V','0',' ','O','K'};
  static const uint8_t m1[9]={'G','O','R','E','V','1',' ','O','K'};
  static const uint8_t m2[9]={'G','O','R','E','V','2',' ','O','K'};
  int r;
  user_tasks_reset();
  nova_console_write("\ngorev doguyor...\n");
  r = user_task_spawn(m0);
  if(r<0){ nova_console_write("spawn0 hata\n"); return; }
  r = user_task_spawn(m1);
  if(r<0){ nova_console_write("spawn1 hata\n"); return; }
  r = user_task_spawn(m2);
  if(r<0){ nova_console_write("spawn2 hata\n"); return; }
  nova_console_write("3 gorev kosuyor (yalitimli)...\n");
  r = user_tasks_run();
  nova_console_write("gorev done=");
  nova_console_write_u32((unsigned)user_tasks_done());
  nova_console_write(" sonuc=");
  nova_console_write_u32((unsigned)(r<0?-r:r));
  nova_console_write(r==0?" (3/3 OK)\n":" (HATA)\n");
}
/* Faz 8: PCI tara + IDE denetleyici ara. */
static void cmd_pci(void){
  nova_pci_dev_t devs[32];
  int n=0, i;
  nova_pci_scan(devs, 32, &n);
  nova_console_write("\npci aygit=");
  nova_console_write_u32((unsigned)n);
  nova_console_put('\n');
  for(i=0;i<n;i++){
    nova_console_write("  ");
    nova_console_write_u32(devs[i].slot);
    nova_console_write(".");
    nova_console_write_u32(devs[i].func);
    nova_console_write(" sinif=");
    nova_console_write_u32(devs[i].cls);
    nova_console_write("/");
    nova_console_write_u32(devs[i].subclass);
    nova_console_write(" id=");
    nova_console_write_u32(devs[i].vendor);
    nova_console_write(":");
    nova_console_write_u32(devs[i].device);
    nova_console_put('\n');
  }
  {
    nova_pci_dev_t ide;
    if(nova_pci_find_class(0x01, 0x01, &ide)==0){
      nova_console_write("IDE denetleyici: yuva ");
      nova_console_write_u32(ide.slot);
      nova_console_put('\n');
    }else nova_console_write("IDE denetleyici bulunamadi\n");
  }
}
/* Faz 12: grafik demosu (mode13 + yazi + cerceve; tusa basinca metne don). */
static void cmd_grafik(void){
  if(nova_fb_init()!=0){ nova_console_write("\ngrafik: yazi tipi okunamadi (metinde kalindi)\n"); return; }
  if(nova_fb_mode13()!=0){ nova_console_write("\ngrafik: kip acilamadi\n"); return; }
  nova_fb_text(4, 2, "NovaOS grafik kipi", 15);
  nova_fb_text(4, 4, "320x200x256 + ROM yazi tipi", 14);
  nova_fb_text(4, 6, "tusa bas: metne don", 11);
  nova_fb_rect(28, 70, 264, 100, 1);
  nova_fb_rect(32, 74, 256, 92, 0);
  nova_fb_text(6, 11, "pencere API sirada (v2.0)", 10);
  while(!kbd_has()) __asm__ volatile("hlt");
  (void)kbd_get();
  nova_fb_mode03();
  nova_console_clear();
  nova_console_write("metin kipe donuldu\n");
}
/* Faz 13: fare yokla (5sn) + rapor. */
static void cmd_fare(void){
  int r = nova_mouse_init();
  nova_console_write("\nfare: ");
  nova_console_write(r==0?"VAR":"YOK");
  nova_console_write(" (yokluk normaldir)\n");
  if(r!=0) return;
  {
    uint32_t t0 = pit_get_ticks();
    int paket = 0;
    nova_console_write("5sn oynat (paket sayiliyor)...\n");
    while(pit_get_ticks() - t0 < 500){
      int dx, dy, b;
      if(nova_mouse_poll(&dx, &dy, &b)==0) paket++;
    }
    nova_console_write("paket=");
    nova_console_write_u32((unsigned)paket);
    nova_console_put('\n');
  }
}
/* v11.3 demo: iki cerceve + icerik + Tab ile odak, q ile cikis (modal).
   Yazi yalnizca odakli pencereye islenir (digeri donuk). Cikista saniyelik
   satir kaldigi yerden devam eder (tick sayaci IRQ ile yurur, kayip yok). */
static void cmd_win(void){
  int a, b, od;
  nova_win_init();
  a = nova_win_open(0, 0, 40, 8, "kabuk");
  b = nova_win_open(4, 2, 40, 8, "durum");
  if(a < 0 || b < 0){ nova_console_write("\npencere acilamadi\n"); return; }
  nova_win_write(a, "NovaOS pencere demosu\n");
  nova_win_write(a, "yazdigin her sey buraya duser\n");
  nova_win_write(b, "durum penceresi (donuk)\n");
  nova_win_write(b, "Tab ile odak degisir\n");
  nova_win_draw();
  nova_console_write("Tab=odak degistir, q=cikis\n");
  for(;;){
    while(kbd_has()){
      char c = kbd_get();
      if(c == 'q' || c == 'Q'){ nova_console_write("\ncikis\n"); return; }
      if(c == '\t'){
        od = nova_win_focused();
        nova_win_focus(od == a ? b : a);
      }else{
        nova_win_route(c);
      }
      nova_win_draw();
      nova_console_write("Tab=odak degistir, q=cikis\n");
    }
    hlt();
  }
}
/* Faz 14: grafikli kurulum sihirbazi (Windows-kurulumu tarzi). */
static void cmd_kur(void){
  int r;
  nova_console_write("\nkurulum sihirbazi aciliyor...\n");
  r = nova_setup_run();
  nova_console_clear();
  if(r==0) nova_console_write("kurulum tamamlandi\n");
  else if(r==1) nova_console_write("kurulumdan cikildi\n");
  else nova_console_write("kurulum yapilamadi\n");
}
static void cmd_vfs(void){
  /* VFS canli demo: mount + kok dizin sayimi (v10.2: ls/cat de ayni kaynagi kullanir) */
  nova_vfs_t vv;
  nova_vfs_file_t dents[16];   /* yigin: 320B gecici, BSS sismez */
  int n = 0, r;
  r = nova_vfs_mount(&vv, (uint8_t*)secbuf);
  nova_console_write("\nvfs mount="); nova_console_write(nova_vfs_err_name(r)); nova_console_write_u32((unsigned)r);
  if(r != NOVA_VFS_OK){ nova_console_write(" (disksiz acilista normal)\n"); return; }
  r = nova_vfs_list(&vv, (uint8_t*)secbuf, dents, 16, &n);
  nova_console_write(" liste="); nova_console_write(nova_vfs_err_name(r));
  if(r == NOVA_VFS_OK){ nova_console_write(" girdi="); nova_console_write_u32((unsigned)n); }
  nova_console_put('\n');
}
static void run_line(void){
  linebuf[linelen]=0;
  if(linelen==0) return;
  if(nova_streq(linebuf,"help")) nova_console_write("\nkomut: help, ver, disk, ls [YOL], cat DOSYA, ac YOL, yaz AD.EXT metin, vfs, novafs, pencere, masa, grafik, fare, gorev, pci, cerceve, syscall, elf, user, kur, clear\n");
  else if(nova_streq(linebuf,"ver")) nova_console_write("\nNovaOS v1.0 (cekirdek+VFS/yazma/yol+NovaFS+konsol/pencere/masaustu+fb+PCI+syscall+ELF/cok-gorevli-ring3+kurulum) + shell v1.0\n");
  else if(nova_streq(linebuf,"disk")) cmd_disk();
  else if(nova_strstart(linebuf,"ls")) cmd_ls(linebuf+2);
  else if(nova_strstart(linebuf,"cat")) cmd_cat(linebuf+3);
  else if(nova_strstart(linebuf,"ac ")) cmd_ac(linebuf+2);
  else if(nova_streq(linebuf,"ac")) cmd_ac("");
  else if(nova_strstart(linebuf,"yaz")) cmd_yaz(linebuf+3);
  else if(nova_streq(linebuf,"novafs")) cmd_novafs();
  else if(nova_streq(linebuf,"gorev")) cmd_gorev();
  else if(nova_streq(linebuf,"pci")) cmd_pci();
  else if(nova_streq(linebuf,"grafik")) cmd_grafik();
  else if(nova_streq(linebuf,"masa")){ nova_console_write("\nmasaustu aciliyor (q=cikis)...\n"); nova_desk_run(); nova_console_clear(); }
  else if(nova_streq(linebuf,"kur")) cmd_kur();
  else if(nova_streq(linebuf,"fare")) cmd_fare();
  else if(nova_streq(linebuf,"vfs")) cmd_vfs();
  else if(nova_streq(linebuf,"pencere")) cmd_win();
  else if(nova_streq(linebuf,"cerceve")){
    nova_console_put('\n');
    nova_console_frame(0, 0, 40, 6, "NovaOS");
    nova_console_status("konsol katmani OK");
  }
  else if(nova_streq(linebuf,"syscall")){
    /* int 0x80 uzerinden canli demo: ticks + write */
    int32_t t=0; __asm__ volatile("int $0x80":"=a"(t):"a"(SYS_TICKS),"b"(0),"c"(0),"d"(0):"memory");
    nova_console_write("\nticks="); nova_console_write_u32((uint32_t)t);
    { static char m[]=" [syscall OK]\n"; int32_t w=0;
      __asm__ volatile("int $0x80":"=a"(w):"a"(SYS_WRITE),"b"((uint32_t)m),"c"(11),"d"(0):"memory");
      if(w!=11) nova_console_write(" [yazma HATA]\n"); }
  }
  else if(nova_streq(linebuf,"elf")){
    /* ELF bicim+yuk dogrulama (ring3'e gecis YOK) */
    int r = elf_selfcheck();
    nova_console_write("\nelf_selfcheck="); nova_console_write_u32((uint32_t)r);
    nova_console_write(r==0?" ( bicim+yuk OK, pencere [0x40000,0x78000) )\n":" ( HATA )\n");
  }
  else if(nova_streq(linebuf,"user")){
    /* ring3 gidis-donus: RING3 OK beklenir, donus 0 */
    nova_console_write("\nring3'e iniliyor...\n");
    int r = user_demo();
    nova_console_write("user_demo="); nova_console_write_u32((uint32_t)r);
    nova_console_write(r==0?" ( donus OK )\n":" ( HATA — MIMARI Faz 7.2 sinirlar )\n");
  }
  else if(nova_streq(linebuf,"clear")) nova_console_clear();
  else nova_console_write("\nbilinmeyen (help yaz)\n");
}
void kernel_main(void){
  cli();
  nova_console_clear();
  serial_init();
  serial_write("NovaOS v0.8 boot\n");
  nova_console_write("NovaOS v1.0 cekirdek\n");
  paging_init();
  paging_map_user(USER_IMG, USER_IMG_SIZE);       /* ring3 demo imaji */
  paging_map_user(USER_STACK_TOP-USER_STACK_SIZE, USER_STACK_SIZE); /* ring3 demo yigini */
  nova_console_write(paging_active() ? "PAGING OK | " : "PAGING HATA\n");
  if(!paging_active()) panic("paging");
  if(!(paging_pt_entry(USER_IMG)&0x04u)) panic("user-page");
  heap_init();
  nova_console_write("HEAP OK | ");
  idt_init();
  pic_remap();
  pit_init(100);
  keyboard_init();
  gdt_init();
  tss_init();
  serial_write("GDT+TSS OK\n");
  sched_init();
  if(thread_create(worker, 0, 1, 0)<0) panic("sched");
  int st = selftest_run();
  if(st!=0){ nova_console_write("SELFTEST HATA: "); nova_console_write(selftest_name(st)); nova_console_write("\n"); panic("selftest"); }
  if(sched_selfcheck()!=0) panic("sched-check");
  if(gdt_selfcheck()!=0) panic("gdt");
  { extern int syscall_selfcheck(void); if(syscall_selfcheck()!=0) panic("syscall"); }
  { extern int elf_selfcheck(void); if(elf_selfcheck()!=0) panic("elf"); }
  nova_console_write("SELFTEST OK | SCHED OK | GDT+TSS OK | SYSCALL OK | ELF OK | IDT+PIT+KBD OK\n");
  serial_write("SELFTEST OK\n");
  paging_lock_code();
  /* kilit dogrulama: .text + .rodata R/O olmali (W biti 0) */
  if((paging_pt_entry(0x10000)&0x02u)!=0) panic("kilit");
  sti();
  serial_write("KOD KILITLI\n");
  nova_setup_run();
  nova_desk_run();
  nova_console_clear();
  nova_console_write("KOD KILITLI. komut: help, ver, disk, ls, cat, ac, yaz, vfs, novafs, pencere, masa, grafik, fare, gorev, pci, cerceve, syscall, elf, user. Her saniye durum satiri.\n> ");
  uint32_t last=0, secs=0, lastwork=0;
  for(;;){
    while(kbd_has()){
      char c=kbd_get();
      serial_put(c);
      if(c=='\n'||c=='\r'){ nova_console_put('\n'); run_line(); linelen=0; nova_console_put('>'); }
      else if(c==8){ if(linelen>0){ linelen--; nova_console_put(8); nova_console_put(' '); nova_console_put(8); } }
      else if((unsigned char)c>=32){ if(linelen<sizeof(linebuf)-1){ linebuf[linelen++]=c; nova_console_put(c); } }
    }
    uint32_t t=pit_get_ticks();
    if(t-last>=100){
      last=t; secs++;
      /* saniyelik invarian denetimi: heap/canary/ESP/scheduler + kod kilidi */
      if(heap_check()!=0 || boot_canary!=0xC0DEF00Du || get_esp()<0x80000u || sched_selfcheck()!=0) panic("bellek");
      if((paging_pt_entry(0x10000)&0x02u)!=0) panic("kilit-bozuldu");
      serial_write("tick\n");
      nova_console_write("\n["); nova_console_write_u32(secs); nova_console_write("sn work=");
      nova_console_write_u32(work-lastwork); lastwork=work; nova_console_write(" switch=");
      nova_console_write_u32(sched_switches()); nova_console_write(" heap=");
      nova_console_write_u32(heap_free_bytes()); nova_console_write("]\n> ");
      /* yari-sarilmis satir varsa korunur: istatistik yeni satira yazildi, komut tamponu durur */
      for(unsigned i=0;i<linelen;i++) nova_console_put(linebuf[i]);
    }
    hlt();
  }
}
