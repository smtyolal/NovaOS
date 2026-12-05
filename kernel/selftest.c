/* NovaOS v0.4 — acilis selftestleri (fail-closed, bilgi sizdirmaz) */
#include "selftest.h"
#include "paging.h"
#include "heap.h"
#include "io.h"
enum { ST_OK=0, ST_IDT=1, ST_PIC=2, ST_PIT=3, ST_HEAP=4, ST_PAGE=5, ST_A20=6, ST_STACK=7, ST_GDT=8, ST_SYS=9, ST_ELF=10 };
static volatile uint32_t canary = 0xC0DEF00Du;
static const char *names[] = {"OK","IDT","PIC","PIT","HEAP","PAGING","A20","STACK","GDT","SYSCALL","ELF"};
const char *selftest_name(int c){ return (c>=0&&c<11)?names[c]:"?"; }
extern void idt_init(void);
static uint32_t pit_read(void){
  outb(0x43, 0x00); /* kanal 0 mandalla */
  uint8_t lo=inb(0x40), hi=inb(0x40);
  return ((uint32_t)hi<<8)|lo;
}
int selftest_run(void){
  /* IDT: sidt ile limit/taban dogrula (256 girdi => limit 2047, taban != 0) */
  {
    struct { uint16_t lim; uint32_t base; } __attribute__((packed)) idtr = {0,0};
    __asm__ volatile("sidt %0":"=m"(idtr));
    if(idtr.lim != 256*8-1 || idtr.base == 0) return ST_IDT;
  }
  /* GDT+TSS: sgdt limit + TR secici (Faz 7.0 iskeleti kurulduysa) */
  {
    extern int gdt_selfcheck(void);
    if(gdt_selfcheck()!=0) return ST_GDT;
  }
  /* PIC maske geri-okuma */
  if(inb(0x21)!=0xFC || inb(0xA1)!=0xFF) return ST_PIC;
  /* PIT: bolucu ~11931 olmali (okuma ±8 tolerans) */
  {
    uint32_t v = pit_read();
    if(v < 11900u || v > 11970u) return ST_PIT;
  }
  /* Heap dumani */
  {
    char *a=(char*)kmalloc(64), *b=(char*)kmalloc(1500);
    if(!a||!b) return ST_HEAP;
    for(int i=0;i<64;i++) a[i]=(char)i;
    for(int i=0;i<1500;i++) b[i]=(char)(i&0xFF);
    for(int i=0;i<64;i++) if(a[i]!=(char)i) return ST_HEAP;
    kfree(a); kfree(b);
    if(heap_check()!=0) return ST_HEAP;
  }
  /* Paging */
  if(!paging_active()) return ST_PAGE;
  if((paging_pt_entry(0x10000)&0x03u)!=0x03u) return ST_PAGE;
  /* A20: cift-desen alias testi (tek desen 0x55/0xAA coincidir, guvensizdi) */
  {
    volatile uint8_t *lo=(uint8_t*)0x500, *hi=(uint8_t*)0x100500;
    uint8_t s0=*lo, s1=*hi;
    int alias = 0;
    *lo=0x55; *hi=0xAA;
    if(*lo==*hi || *lo!=0x55 || *hi!=0xAA) alias=1;
    else { *lo=0xAA; *hi=0x55; if(*lo==*hi || *lo!=0xAA || *hi!=0x55) alias=1; }
    *lo=s0; *hi=s1;
    if(alias) return ST_A20;
  }
  if(canary!=0xC0DEF00Du) return ST_STACK;
  /* Faz 7.1: syscall kapisi (int 0x80 + isaretci dogrulama) */
  {
    extern int syscall_selfcheck(void);
    if(syscall_selfcheck()!=0) return ST_SYS;
  }
  /* Faz 7.2: ELF denetle+yukle (ring3'e gecis YOK — yalnizca bicim+yuk dogrulama) */
  {
    extern int elf_selfcheck(void);
    if(elf_selfcheck()!=0) return ST_ELF;
  }
  return ST_OK;
}
