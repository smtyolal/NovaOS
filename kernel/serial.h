// NovaOS COM1 seri log (QEMU -serial yakalama + gercek donanim debug)
// Arastirma: OSDev Serial_Ports (117 kaynak suzgeci): 0x3F8, 8N1, THR-bos poll, DLAB bolucu.
#ifndef NOVA_SERIAL_H
#define NOVA_SERIAL_H
void serial_init(void);
void serial_put(char c);
void serial_write(const char *s);
int serial_ok(void);
#endif
