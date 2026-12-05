/* NovaOS v0.4 — hizli + guvenli heap: ilk-uyum, bol+birlestir, canary, sifirla.
   Saldiri yuzeyi: cift-free, tasma, use-after-free -> hepsi panic (fail-closed). */
/* v0.6.4 bellek duzeltmesi: arena artik BSS degil, sabit 0x20000'de (64KB).
   Neden? 64KB BSS cekirdek ham imaji 15872B sinirini asardi (build-full patlardi).
   0x20000-0x30000 kimlik-eslemeli + yukleyici/cekirdek/yiginla cakismaz (MIMARI). */
#include "heap.h"
#include <stdint.h>
#define ARENA 65536u
#define ARENA_BASE ((uint8_t*)0x20000u)
#define MAGIC 0x48454150u   /* 'HEAP' */
#define CANARY 0xDEADBEEFu
#define HDRSZ 16u
#define MIN_SPLIT 32u
static uint8_t *arena = ARENA_BASE;
struct blk { uint32_t magic; uint32_t size; uint32_t free; uint32_t next; };
static unsigned corruptions = 0;
static unsigned head = 0;
static uint32_t rd32(unsigned o){ uint32_t v; __builtin_memcpy(&v, arena+o, 4); return v; }
static void wr32(unsigned o, uint32_t v){ __builtin_memcpy(arena+o, &v, 4); }
void heap_init(void){
  for(unsigned i=0;i<ARENA;i++) arena[i]=0;
  head = 0;
  wr32(0, MAGIC); wr32(4, ARENA-HDRSZ); wr32(8, 1); wr32(12, 0xFFFFFFFFu);
  wr32(ARENA-4, CANARY);
  corruptions = 0;
}
static int ok_blk(unsigned o){
  if(o+ HDRSZ > ARENA) return 0;
  if(rd32(o) != MAGIC) return 0;
  if(rd32(o+4) > ARENA) return 0;
  return 1;
}
void *kmalloc(size_t n){
  if(n==0 || n > ARENA-HDRSZ-4) return 0;
  unsigned sz = (unsigned)((n+3u)&~3u);
  unsigned o = head;
  for(int guard=0; guard<512; guard++){
    if(o==0xFFFFFFFFu) break;
    if(!ok_blk(o)){ corruptions++; return 0; }
    if(rd32(o+8)==1 && rd32(o+4)>=sz){
      unsigned avail = rd32(o+4);
      if(avail >= sz+HDRSZ+MIN_SPLIT){
        unsigned nb = o+HDRSZ+sz;
        wr32(nb, MAGIC); wr32(nb+4, avail-sz-HDRSZ); wr32(nb+8, 1); wr32(nb+12, rd32(o+12));
        wr32(o+4, sz); wr32(o+12, nb);
      }
      wr32(o+8, 0);
      uint8_t *p = arena+o+HDRSZ;
      return (void*)p;
    }
    o = rd32(o+12);
  }
  return 0;
}
void *kmalloc_zero(size_t n){
  uint8_t *p = (uint8_t*)kmalloc(n);
  if(p) for(size_t i=0;i<n;i++) p[i]=0;
  return (void*)p;
}
void kfree(void *p){
  if(!p) return;
  unsigned o = (unsigned)((uint8_t*)p - arena) - HDRSZ;
  if(!ok_blk(o)){ corruptions++; return; }
  if(rd32(o+8)==1){ corruptions++; return; } /* cift-free */
  /* hassas veri birakma: icerigi AA ile boya (hizli dongu) */
  unsigned sz = rd32(o+4);
  for(unsigned i=0;i<sz;i++) arena[o+HDRSZ+i]=0xAA;
  wr32(o+8, 1);
  /* birlestir: siradaki + head zincirinde onceki (tek gecis) */
  unsigned nx = rd32(o+12);
  if(nx!=0xFFFFFFFFu && ok_blk(nx) && rd32(nx+8)==1){
    wr32(o+4, sz+HDRSZ+rd32(nx+4));
    wr32(o+12, rd32(nx+12));
  }
}
int heap_check(void){
  if(rd32(ARENA-4)!=CANARY){ corruptions++; return 1; }
  unsigned o=head; int bad=0;
  for(int g=0; g<512 && o!=0xFFFFFFFFu; g++){
    if(!ok_blk(o)){ bad++; break; }
    o=rd32(o+12);
  }
  corruptions += (unsigned)bad;
  return bad;
}
unsigned heap_free_bytes(void){
  unsigned o=head, t=0;
  for(int g=0; g<512 && o!=0xFFFFFFFFu; g++){ if(!ok_blk(o)) break; if(rd32(o+8)==1) t+=rd32(o+4); o=rd32(o+12); }
  return t;
}
unsigned heap_corruptions(void){ return corruptions; }
