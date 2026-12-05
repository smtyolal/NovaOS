/* NovaOS v0.3 — IDT kurulumu (256 girdi, 32-bit interrupt gate) */
#include "idt.h"
static struct idt_entry idt[256];
static struct idt_ptr idtp;
void idt_set(int n, uint32_t h, uint8_t attr){
  if(n<0||n>255) return;
  idt[n].off_lo = (uint16_t)(h & 0xFFFF);
  idt[n].sel = 0x08; /* kod segmenti (GDT) */
  idt[n].zero = 0;
  idt[n].attr = attr; /* 0x8E = present, DPL0, 32-bit interrupt */
  idt[n].off_hi = (uint16_t)((h>>16) & 0xFFFF);
}
void idt_init(void){
  for(int i=0;i<256;i++) idt_set(i, (uint32_t)fault_stub, 0x8E);
  idt_set(32, (uint32_t)irq0_stub, 0x8E); /* IRQ0: PIT */
  idt_set(33, (uint32_t)irq1_stub, 0x8E); /* IRQ1: klavye */
  /* Faz 7.1: int 0x80 syscall kapisi DPL3 (0xEE) — ring3'ten cagrilabilir, CPL0'dan da calisir */
  idt_set(0x80, (uint32_t)syscall_stub, 0xEE);
  idtp.limit = (uint16_t)(sizeof(idt)-1);
  idtp.base = (uint32_t)&idt[0];
  idt_load((uint32_t)&idtp);
}
