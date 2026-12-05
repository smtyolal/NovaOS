/* NovaOS fare uygulamasi: 8042 yardimci-kanal konusma + 3 baytlik paket cozme.
   Tum beklemeler PIT tavanli (pit_get_ticks + 100); kart yoksa sessizce -1.
   Not: IRQ12 baglanmaz — masaustu dongusu yoklar (klavye kesmesi surer). */
#include "nova_mouse.h"
#include "../io.h"
#include "../pit.h"

static int var = 0;
static uint8_t pkt[3];
static int ppos = 0;
static int son_btn = 0;

static int cikti_bos(uint32_t son){
  while(inb(0x64) & 0x02){
    if((int32_t)(pit_get_ticks() - son) >= 0) return 0;
  }
  return 1;
}
static int girdi_dolu(uint32_t son){
  while(!(inb(0x64) & 0x01)){
    if((int32_t)(pit_get_ticks() - son) >= 0) return 0;
  }
  return 1;
}
/* Yardimciya bayt gonder: D4 + veri; ACK (0xFA) beklenir. */
static int aux_yaz(uint8_t v){
  uint32_t son = pit_get_ticks() + 100;
  if(!cikti_bos(son)) return 0;
  outb(0x64, 0xD4);
  if(!cikti_bos(pit_get_ticks() + 100)) return 0;
  outb(0x60, v);
  if(!girdi_dolu(pit_get_ticks() + 100)) return 0;
  return inb(0x60) == 0xFA;
}

int nova_mouse_init(void){
  uint32_t son;
  uint8_t ccb;
  var = 0;
  ppos = 0;
  son_btn = 0;
  /* 8042 var mi? (yoksa 0xFF doner — sanalda her zaman vardir) */
  if(inb(0x64) == 0xFF) return -1;
  /* yardimciyi ac */
  son = pit_get_ticks() + 100;
  if(!cikti_bos(son)) return -1;
  outb(0x64, 0xA8);
  /* denetleyici baytini oku: bit5=yardimci, bit1=yardimci-kesme */
  son = pit_get_ticks() + 100;
  if(!cikti_bos(son)) return -1;
  outb(0x64, 0x20);
  if(!girdi_dolu(pit_get_ticks() + 100)) return -1;
  ccb = inb(0x60);
  if(!(ccb & 0x20)) return -1;  /* yardimci kanali yok */
  ccb |= 0x02;  /* yardimci kesmesi ac (yoklama da calisir) */
  /* NOT: ceviri biti (bit6) aynen korunur — klavye set-1 taramasi bozulmamali. */
  son = pit_get_ticks() + 100;
  if(!cikti_bos(son)) return -1;
  outb(0x64, 0x60);
  if(!cikti_bos(pit_get_ticks() + 100)) return -1;
  outb(0x60, ccb);
  /* varsayilan + akis ac */
  if(!aux_yaz(0xF6)) return -1;
  if(!aux_yaz(0xF4)) return -1;
  var = 1;
  return 0;
}

int nova_mouse_present(void){ return var; }

int nova_mouse_poll(int *dx, int *dy, int *btn){
  uint8_t durum;
  if(!var) return -1;
  durum = inb(0x64);
  if(!(durum & 0x01)) return -1;     /* veri yok (normal) */
  if(!(durum & 0x20)) return -1;     /* yardimci verisi degil: klavyeye birak */
  {
    uint8_t b = inb(0x60);
    if(ppos == 0 && !(b & 0x08)){
      ppos = 0;  /* eszaman kaybi: paketi dusur */
      return -1;
    }
    pkt[ppos++] = b;
    if(ppos < 3) return -1;
    ppos = 0;
    {
      int x = pkt[1], y = pkt[2];
      if(pkt[0] & 0x10) x -= 256;
      if(pkt[0] & 0x20) y -= 256;
      if(x > 255) x = 255; if(x < -255) x = -255;
      if(y > 255) y = 255; if(y < -255) y = -255;
      son_btn = pkt[0] & 0x07;
      if(dx) *dx = x;
      if(dy) *dy = y;
      if(btn) *btn = son_btn;
      return 0;
    }
  }
}
