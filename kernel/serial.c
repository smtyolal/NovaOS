/* NovaOS COM1 (0x3F8) — boot/log yakalama. QEMU: -serial file:out/serial.log
   VBox: yok (sessiz basarisizlik — fail-soft, cunku seri kart olmayabilir).
   Hiz: 38400 (bolucu 3) 8N1; kesme YOK (polling, shell ile yaris yok). */
#include "serial.h"
#include "io.h"
#define C_DATA 0x3F8
#define C_INT  0x3F9
#define C_DIVL 0x3F8
#define C_DIVH 0x3F9
#define C_LCR  0x3FB
#define C_MCR  0x3FC
#define C_LSR  0x3FD
static int ready = 0;
void serial_init(void){
  /* kart var mi? LSR 0xFF = floating bus (yok) */
  if(inb(C_LSR)==0xFF){ ready=0; return; }
  outb(C_INT, 0x00);          /* kesmeler kapali */
  outb(C_LCR, 0x80);          /* DLAB ac */
  outb(C_DIVL, 0x03);         /* 38400 */
  outb(C_DIVH, 0x00);
  outb(C_LCR, 0x03);          /* 8N1, DLAB kapat */
  outb(C_MCR, 0x0B);          /* RTS+DTR+OUT2 (IRQ kapali ama hat aktif) */
  (void)inb(C_DATA);          /* kalan bayti bosalt */
  ready = (inb(C_LSR)!=0xFF);
}
int serial_ok(void){ return ready; }
void serial_put(char c){
  if(!ready) return;
  for(int i=0;i<100000;i++){
    if(inb(C_LSR)&0x20){ outb(C_DATA,(uint8_t)c); return; }
  }
  /* timeout: kart kilitli — sessiz birak (panic YOK, cunku log yan kanal) */
}
void serial_write(const char *s){
  if(!s) return;
  for(;*s;s++){ if(*s=='\n') serial_put('\r'); serial_put(*s); }
}
