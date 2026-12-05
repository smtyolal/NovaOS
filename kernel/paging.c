/* NovaOS v0.4 — paging: kimlik esleme (4KB sayfa), WP + kod kilitleme.
   Not: 32-bit non-PAE'de NX biti yoktur; mitigasyon = W^X-lite (kod R/O) + WP.
   Yol haritasi: PAE + NX (v1.0). */
#include "paging.h"
#define PDE ((volatile uint32_t*)0x9000)
#define PT0 ((volatile uint32_t*)0xA000)
extern char _code_start, _code_end, _rodata_start, _rodata_end;
static inline void invlpg(uint32_t a){ __asm__ volatile("invlpg (%0)"::"r"(a):"memory"); }
void paging_init(void){
  for(int i=0;i<1024;i++){ PDE[i]=0; PT0[i]=0; }
  for(unsigned i=0;i<1024;i++) PT0[i]=(i*0x1000u)|0x03u; /* P|W, supervisor */
  PDE[0]=((uint32_t)PT0)|0x03u;
  __asm__ volatile("mov %0, %%cr3"::"r"((uint32_t)PDE):"memory");
  uint32_t cr0;
  __asm__ volatile("mov %%cr0, %0":"=r"(cr0));
  cr0 |= 0x80010000u; /* PG(31) + WP(16) */
  __asm__ volatile("mov %0, %%cr0"::"r"(cr0):"memory");
}
int paging_active(void){
  uint32_t cr0; __asm__ volatile("mov %%cr0, %0":"=r"(cr0));
  return (cr0 & 0x80000000u) && (cr0 & 0x00010000u);
}
uint32_t paging_pt_entry(unsigned v){ return PT0[v>>12]; }
/* Faz 7.3: gorev yalitimi — calismayan gorevin sayfalari supervisor'a
   cekilir; yalnizca kosan gorevin penceresi U/S kalir (yanlis erisim fault). */
void paging_map_supervisor(uint32_t start, uint32_t size){
  if(size==0) return;
  uint32_t s=start&~0xFFFu, e=(start+size+0xFFFu)&~0xFFFu;
  if(e<s || e>0x400000u) return;
  for(uint32_t a=s; a<e; a+=0x1000u){
    PT0[a>>12] &= ~0x04u;  /* U/S kapat */
    invlpg(a);
  }
}
/* Faz 7.2: ring3 demo araligini kullanici-erisilir yap (U/S=1).
   Cekirdek metni supervisor kalir; gorev-arasi kapatma Faz 7.3'te. */
void paging_map_user(uint32_t start, uint32_t size){
  if(size==0) return;
  uint32_t s=start&~0xFFFu, e=(start+size+0xFFFu)&~0xFFFu;
  if(e<s || e>0x400000u) return;
  for(uint32_t a=s; a<e; a+=0x1000u){
    PT0[a>>12] |= 0x04u;  /* U/S */
    invlpg(a);
  }
}
static void lock_range(uint32_t s, uint32_t e){
  if(e<=s) return;
  for(uint32_t a=s&~0xFFFu; a<e; a+=0x1000u){
    PT0[a>>12] &= ~0x02u; /* W bitini kaldir */
    invlpg(a);
  }
}
void paging_lock_code(void){
  /* W^X-lite genisletildi: .text + .rodata salt-okunur (v0.5.1 sertlestirme) */
  lock_range((uint32_t)&_code_start, (uint32_t)&_code_end);
  lock_range((uint32_t)&_rodata_start, (uint32_t)&_rodata_end);
}
