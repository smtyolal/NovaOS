#ifndef NOVA_IDT_H
#define NOVA_IDT_H
#include <stdint.h>
struct idt_entry { uint16_t off_lo; uint16_t sel; uint8_t zero; uint8_t attr; uint16_t off_hi; } __attribute__((packed));
struct idt_ptr { uint16_t limit; uint32_t base; } __attribute__((packed));
void idt_init(void);
void idt_set(int n, uint32_t handler, uint8_t attr);
extern void idt_load(uint32_t ptr_addr);
extern void fault_stub(void);
extern void irq0_stub(void);
extern void irq1_stub(void);
extern void syscall_stub(void);
#endif
