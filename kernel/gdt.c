/* NovaOS GDT+TSS (Faz 7.0 iskelet). Segmentler flat 4GB:
   0x00 null | 0x08 kod DPL0 | 0x10 veri DPL0 | 0x18 kod DPL3 | 0x20 veri DPL3 | 0x28 TSS.
   Neden simdi? Ring3'e gecmeden once TSS + DPL3 hazir olmali; aksi halde ilk
   syscall triple-fault yapar (OSDev Getting_to_Ring_3 uyarisi). Su an CPL=0'deyiz,
   eski seciciler (0x08/0x10) birebir ayni kalir — gecis risksiz. */
#include "gdt.h"
struct __attribute__((packed)) gdt_e { uint16_t lim0; uint16_t base0; uint8_t base1; uint8_t acc; uint8_t lim1; uint8_t base2; };
struct __attribute__((packed)) gdtr { uint16_t lim; uint32_t base; };
struct __attribute__((packed)) tss32 {
  uint32_t prev, esp0, ss0, esp1, ss1, esp2, ss2, cr3, eip, eflags;
  uint32_t eax, ecx, edx, ebx, esp, ebp, esi, edi;
  uint32_t es, cs, ss, ds, fs, gs, ldt; uint16_t trap; uint16_t iomap;
};
static struct gdt_e gdt[6];
static struct tss32 tss;
static void set(int i, uint32_t base, uint32_t lim, uint8_t acc, uint8_t gran){
  gdt[i].lim0=(uint16_t)(lim&0xFFFF); gdt[i].base0=(uint16_t)(base&0xFFFF);
  gdt[i].base1=(uint8_t)((base>>16)&0xFF); gdt[i].acc=acc;
  gdt[i].lim1=(uint8_t)(((lim>>16)&0x0F)|((gran&0xF0))); gdt[i].base2=(uint8_t)((base>>24)&0xFF);
}
void gdt_init(void){
  set(0, 0,0,0,0);
  set(1, 0,0xFFFFF,0x9A,0xCF);   /* kod DPL0: loader ile ayni */
  set(2, 0,0xFFFFF,0x92,0xCF);   /* veri DPL0 */
  set(3, 0,0xFFFFF,0xFA,0xCF);   /* kod DPL3 (Faz 7.1) */
  set(4, 0,0xFFFFF,0xF2,0xCF);   /* veri DPL3 */
  uint32_t tb=(uint32_t)&tss;
  set(5, tb,sizeof(tss)-1,0x89,0x00); /* TSS available, DPL0, byte-gran */
  struct gdtr g={sizeof(gdt)-1, (uint32_t)gdt};
  __asm__ volatile("lgdt %0"::"m"(g));
  /* CS'yi yeni GDT'den yukle (far jmp), veri secicileri tazele */
  __asm__ volatile("ljmp $0x08, $1f\n1:\n mov $0x10, %%ax\n mov %%ax, %%ds\n mov %%ax, %%es\n mov %%ax, %%ss\n":::"eax");
  /* FS/GS 0'da kalir (TLS Faz 8) */
  __asm__ volatile("xor %%eax, %%eax\n mov %%ax, %%fs\n mov %%ax, %%gs":::"eax");
}
void tss_init(void){
  __builtin_memset(&tss,0,sizeof(tss));
  tss.ss0=0x10; tss.esp0=0x90000u;   /* ring-gecisinde cekirdek yigini */
  tss.cs=0x0B; tss.ss=tss.ds=tss.es=tss.fs=tss.gs=0x13; /* Faz 7.1 varsayilanlari */
  tss.iomap=sizeof(tss);             /* IO izin bitmap'i yok (tum portlar yasak) */
  __asm__ volatile("ltr %%ax"::"a"((uint16_t)0x28));
}
uint16_t tss_selector(void){
  uint16_t tr=0; __asm__ volatile("str %0":"=r"(tr)); return tr;
}
/* Faz 7.3: gorev degisiminde TSS.esp0 o gorevin cekirdek yiginina cevrilir.
   Boylece CPL3->0 gecisinde her gorev kendi yiginina duser (karisma yok). */
void tss_set_esp0(uint32_t esp){
  tss.esp0 = esp;
}
int gdt_selfcheck(void){
  struct gdtr g={0,0}; __asm__ volatile("sgdt %0":"=m"(g));
  if(g.lim!=sizeof(gdt)-1 || g.base==0) return 1;
  if(tss_selector()!=0x28) return 2;
  /* TSS mesgul biti LTR sonrasi kurulmus olmali (AR byte okunamaz; TR yeterli) */
  return 0;
}
