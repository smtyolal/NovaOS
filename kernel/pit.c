/* NovaOS v0.3 — PIT kanal 0, kare dalga, sistem saati */
#include "pit.h"
#include "io.h"
#include "pic.h"
volatile uint32_t pit_ticks = 0;
extern int kbd_on_tick(void); /* klavye fırtına sayacını sıfırlar */
void pit_init(uint32_t hz){
  if(hz < 20) hz = 20;
  if(hz > 1000) hz = 1000;
  uint32_t div = 1193180u / hz;
  outb(0x43, 0x36); /* kanal 0, lo/hi, mod 3 */
  outb(0x40, (uint8_t)(div & 0xFF));
  outb(0x40, (uint8_t)((div >> 8) & 0xFF));
}
uint32_t pit_get_ticks(void){ return pit_ticks; }
/* IRQ0 gövdesi (isr.asm'den çağrılır) */
extern void sched_tick(void);
void irq0_handler(void){
  pit_ticks++;
  kbd_on_tick();
  sched_tick();      /* EOI'dan ONCE: her IRQ'nun EOI'si kesilen gorev donunce calisir */
  pic_send_eoi(0);
}
