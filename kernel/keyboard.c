/* NovaOS v0.3 — PS/2 klavye: scancode set-1, halka tampon, fırtına koruması */
#include "keyboard.h"
#include "io.h"
#include "pic.h"
#define KBD_DATA 0x60
#define KBD_STAT 0x64
#define RING 256
static char ring[RING];
static volatile unsigned head = 0, tail = 0;
static int shift = 0;
/* Fırtına koruması: bir tick içinde 200+ tuş kesmesi gelirse IRQ1'i 50 tick maskele */
static volatile unsigned per_tick = 0;
static volatile unsigned mask_left = 0;
static volatile unsigned storms = 0;
/* Basit US haritası; TR-Q için faz-6'da genişletilecek (not: TODO-TRKBD) */
static const char nomap[128] = {
  0,27,'1','2','3','4','5','6','7','8','9','0','-','=',8,
  '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',0,
  'a','s','d','f','g','h','j','k','l',';','\'',0,0,
  'z','x','c','v','b','n','m',',','.','/',0,0,0,' ',0,
};
static const char shiftmap[128] = {
  0,27,'!','@','#','$','%','^','&','*','(',')','_','+',8,
  '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',0,
  'A','S','D','F','G','H','J','K','L',':','"',0,0,
  'Z','X','C','V','B','N','M','<','>','?',0,0,0,' ',0,
};
static void push(char c){
  unsigned n = (head + 1) % RING;
  if(n == tail) return; /* tampon doluysa düşür (taşmaya kapalı) */
  ring[head] = c; head = n;
}
void keyboard_init(void){
  head = tail = 0; shift = 0; per_tick = 0; mask_left = 0;
  /* Yapismis BIOS verisini bosalt */
  for(int i=0;i<16;i++){ if(inb(KBD_STAT) & 0x01) (void)inb(KBD_DATA); }
  /* Taramayi ac (0xF4), ACK (0xFA) bekle — zaman asimli, yumusak dusus:
     BIOS genelde acik birakir; cevap gelmezse yine devam (fail-soft). */
  for(int t=0;t<100000;t++){ if(!(inb(KBD_STAT)&0x02)) break; }
  outb(KBD_DATA, 0xF4);
  for(int t=0;t<100000;t++){
    if(inb(KBD_STAT)&0x01){ uint8_t r=inb(KBD_DATA); if(r==0xFA||r==0xFE) break; }
  }
  for(int i=0;i<16;i++){ if(inb(KBD_STAT) & 0x01) (void)inb(KBD_DATA); }
  pic_set_mask(1, 0); /* IRQ1 acik */
}
int kbd_has(void){ return head != tail; }
char kbd_get(void){
  if(!kbd_has()) return 0;
  char c = ring[tail]; tail = (tail + 1) % RING;
  return c;
}
int kbd_storm_active(void){ return mask_left > 0; }
int kbd_on_tick(void){
  if(mask_left > 0){
    mask_left--;
    if(mask_left == 0){ pic_set_mask(1, 0); }
  }
  per_tick = 0;
  return 0;
}
void irq1_handler(void){
  uint8_t st = inb(KBD_STAT);
  if(st & 0x01){
    uint8_t sc = inb(KBD_DATA);
    per_tick++;
    if(per_tick > 200 && mask_left == 0){
      /* Fırtına: IRQ1'i geçici maskele, tamponu kilitleme */
      mask_left = 50; storms++;
      pic_set_mask(1, 1);
      pic_send_eoi(1);
      return;
    }
    if(mask_left == 0){
      if(sc == 0x2A || sc == 0x36) shift = 1;
      else if(sc == 0xAA || sc == 0xB6) shift = 0;
      else if(!(sc & 0x80)){
        char c = (sc < 128) ? (shift ? shiftmap[sc] : nomap[sc]) : 0;
        if(c) push(c);
      }
    }
  }
  pic_send_eoi(1);
}
