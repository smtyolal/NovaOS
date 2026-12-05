/* NovaOS v0.3 — 8259 PIC yeniden eşleme (IRQ -> INT 0x20-0x2F) */
#include "pic.h"
#include "io.h"
#define PIC1_CMD 0x20
#define PIC1_DAT 0x21
#define PIC2_CMD 0xA0
#define PIC2_DAT 0xA1
static void io_wait(void){ outb(0x80, 0); }
void pic_remap(void){
  outb(PIC1_CMD, 0x11); io_wait();
  outb(PIC2_CMD, 0x11); io_wait();
  outb(PIC1_DAT, 0x20); io_wait(); /* master: INT 32-39 */
  outb(PIC2_DAT, 0x28); io_wait(); /* slave:  INT 40-47 */
  outb(PIC1_DAT, 0x04); io_wait(); /* slave @ IRQ2 */
  outb(PIC2_DAT, 0x02); io_wait();
  outb(PIC1_DAT, 0x01); io_wait(); /* 8086 modu */
  outb(PIC2_DAT, 0x01); io_wait();
  /* Yalnızca IRQ0 (PIT) + IRQ1 (klavye) açık, gerisi maskeli.
     0xFC = 1111_1100 -> bit0,bit1 açık. Slave tamamı maskeli. */
  outb(PIC1_DAT, 0xFC); io_wait();
  outb(PIC2_DAT, 0xFF); io_wait();
}
void pic_send_eoi(uint8_t irq){
  if(irq >= 8) outb(PIC2_CMD, 0x20);
  outb(PIC1_CMD, 0x20);
}
void pic_set_mask(uint8_t irq, int masked){
  uint16_t port = (irq < 8) ? PIC1_DAT : PIC2_DAT;
  uint8_t bit = (uint8_t)(1 << (irq % 8));
  uint8_t m = inb(port);
  if(masked) m |= bit; else m &= (uint8_t)~bit;
  outb(port, m);
}
