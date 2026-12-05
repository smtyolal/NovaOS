/* NovaOS Faz 7.2 — ELF32 denetle + yukle (isaretci disiplini Faz 7.1 ile ayni) */
#include "elf.h"
#define PT_LOAD 1u
#define PF_R 4u
static void mcpy(void *d, const void *s, uint32_t n){
  uint8_t *a=(uint8_t*)d; const uint8_t *b=(const uint8_t*)s;
  for(uint32_t i=0;i<n;i++) a[i]=b[i];
}
static void mset(void *d, uint8_t v, uint32_t n){
  uint8_t *a=(uint8_t*)d; for(uint32_t i=0;i<n;i++) a[i]=v;
}
/* yukleme penceresi cakisma kurali: [s,e) tamamen [MIN,MAX) icinde olmali */
static int win_ok(uint32_t s, uint32_t len){
  if(len==0 || len>0x10000u) return 0;
  uint32_t e=s+len;
  if(e<s) return 0;
  if(s<ELF_LOAD_MIN || e>ELF_LOAD_MAX) return 0;
  return 1;
}
int elf_check(const void *buf, uint32_t len){
  if(!buf || len<52) return -1;
  const uint8_t *b=(const uint8_t*)buf;
  if(b[0]!=0x7F||b[1]!='E'||b[2]!='L'||b[3]!='F') return -2;  /* sihir */
  if(b[4]!=1) return -3;   /* 32-bit degil */
  if(b[5]!=1) return -4;   /* LE degil */
  if(b[6]!=1) return -5;   /* version */
  const struct elf32_ehdr *e=(const struct elf32_ehdr*)buf;
  if(e->type!=2) return -6;     /* EXEC degil */
  if(e->mach!=3) return -7;     /* i386 degil */
  if(e->ver2!=1) return -8;
  if(e->ehsize!=52) return -9;
  if(e->phentsize!=56) return -10;
  if(e->phnum==0 || e->phnum>8) return -11;  /* PHDR tavani */
  uint32_t pht_end = e->phoff + (uint32_t)e->phnum*56u;
  if(e->phoff<52 || pht_end<e->phoff || pht_end>len) return -12;
  int have_rx=0;
  for(unsigned i=0;i<e->phnum;i++){
    const struct elf32_phdr *p=(const struct elf32_phdr*)(b+e->phoff+i*56u);
    if(p->type!=PT_LOAD) continue;
    if(p->filesz>p->memsz) return -13;
    if(p->memsz>0x10000u) return -14;
    uint32_t fend=p->offset+p->filesz;
    if(p->filesz>0 && (fend<p->offset || fend>len)) return -15;  /* dosya disi */
    if(!win_ok(p->vaddr, p->memsz)) return -16;  /* pencere disi */
    /* pencere-ici cakisma: iki PT_LOAD ust uste binemez */
    for(unsigned j=0;j<i;j++){
      const struct elf32_phdr *q=(const struct elf32_phdr*)(b+e->phoff+j*56u);
      if(q->type!=PT_LOAD) continue;
      uint32_t a0=q->vaddr, a1=a0+q->memsz, c0=p->vaddr, c1=c0+p->memsz;
      if(c0<a1 && a0<c1) return -17;
    }
    if(p->flags&PF_R) have_rx=1;
  }
  if(!have_rx) return -19;
  /* entry yuklenen bir parcanin filesz icinde mi? (ustteki dongude bakildi; burada kesinle) */
  {
    int ok=0;
    for(unsigned i=0;i<e->phnum;i++){
      const struct elf32_phdr *p=(const struct elf32_phdr*)(b+e->phoff+i*56u);
      if(p->type!=PT_LOAD) continue;
      if(e->entry>=p->vaddr && e->entry<p->vaddr+p->filesz){ ok=1; break; }
    }
    if(!ok) return -20;
  }
  return 0;
}
int elf_load(const void *buf, uint32_t len, uint32_t *entry_out){
  int r = elf_check(buf, len);
  if(r!=0) return r;
  const uint8_t *b=(const uint8_t*)buf;
  const struct elf32_ehdr *e=(const struct elf32_ehdr*)buf;
  for(unsigned i=0;i<e->phnum;i++){
    const struct elf32_phdr *p=(const struct elf32_phdr*)(b+e->phoff+i*56u);
    if(p->type!=PT_LOAD) continue;
    mcpy((void*)p->vaddr, b+p->offset, p->filesz);
    if(p->memsz>p->filesz) mset((void*)(p->vaddr+p->filesz), 0, p->memsz-p->filesz);
  }
  if(entry_out) *entry_out=e->entry;
  return 0;
}
/* minimal EXEC: EHDR + 1 PT_LOAD(R+X) + yuk. filesz<=cap sarti disinda tasma yok. */
int elf_build(void *buf, uint32_t cap, uint32_t vaddr,
              const void *payload, uint32_t payload_len, uint32_t *len_out){
  if(!buf || !payload || payload_len==0 || payload_len>512) return -1;
  uint32_t total = 52u+56u+payload_len;
  if(total>cap) return -2;
  if(!win_ok(vaddr, payload_len)) return -3;
  uint8_t *b=(uint8_t*)buf;
  mset(b, 0, total);
  b[0]=0x7F; b[1]='E'; b[2]='L'; b[3]='F'; b[4]=1; b[5]=1; b[6]=1;
  struct elf32_ehdr *e=(struct elf32_ehdr*)buf;
  e->type=2; e->mach=3; e->ver2=1;
  e->entry=vaddr; e->phoff=52;
  e->ehsize=52; e->phentsize=56; e->phnum=1;
  struct elf32_phdr *p=(struct elf32_phdr*)(b+52);
  p->type=PT_LOAD; p->offset=108; p->vaddr=vaddr; p->paddr=vaddr;
  p->filesz=payload_len; p->memsz=payload_len; p->flags=PF_R|1u; p->align=0x1000u;
  mcpy(b+108, payload, payload_len);
  if(len_out) *len_out=total;
  return 0;
}
/* selfcheck: kur -> denetle -> 0x60000'e yukle -> bayt karsilastir + negatif testler */
int elf_selfcheck(void){
  static uint8_t img[256];
  static const uint8_t pay[7]={'E','L','F','-','O','K','\n'};
  uint32_t ilen=0;
  if(elf_build(img, sizeof(img), 0x60000u, pay, sizeof(pay), &ilen)!=0) return 1;
  if(elf_check(img, ilen)!=0) return 2;
  {
    uint32_t entry=0;
    if(elf_load(img, ilen, &entry)!=0) return 3;
    if(entry!=0x60000u) return 4;
    volatile uint8_t *m=(volatile uint8_t*)0x60000u;
    for(unsigned i=0;i<sizeof(pay);i++) if(m[i]!=pay[i]) return 5;
    mset((void*)0x60000u, 0, sizeof(pay));  /* iz birakma */
  }
  /* negatifler: sihir, makine, pencere-disi, entry-disi */
  { static uint8_t bad[256]; mcpy(bad, img, ilen);
    bad[0]=0; if(elf_check(bad, ilen)!=-2) return 6; }
  { static uint8_t bad[256]; mcpy(bad, img, ilen);
    ((struct elf32_ehdr*)bad)->mach=20; if(elf_check(bad, ilen)!=-7) return 7; }
  { static uint8_t bad[256]; mcpy(bad, img, ilen);
    ((struct elf32_phdr*)(bad+52))->vaddr=0x10000u;  /* cekirdek ustu yasak */
    if(elf_check(bad, ilen)!=-16) return 8; }
  { static uint8_t bad[256]; mcpy(bad, img, ilen);
    ((struct elf32_ehdr*)bad)->entry=0x60100u;  /* yuk disi */
    if(elf_check(bad, ilen)!=-20) return 9; }
  return 0;
}
