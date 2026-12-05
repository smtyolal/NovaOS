// NovaOS Faz 7.0 — cekirdek GDT + TSS iskeleti (ring0'da hazirlik, ring3 henuz yok)
// Arastirma: OSDev GDT/TSS/Getting_to_Ring_3 + Intel SDM C3 (117 kaynak).
// Karar: loader GDT'si (0x08/0x10) ile ayni taban/limitte cekirdek GDT'si kurulur;
// DPL3 segmentleri + TSS simdiden eklenir ama CPL=0'de kalinir (guvenli gecis).
// TSS: esp0/ss0 ring-gecisi icin (Faz 7.1'de int 0x80 kullanir), iomap kapali.
#ifndef NOVA_GDT_H
#define NOVA_GDT_H
#include <stdint.h>
void gdt_init(void);        // cekirdek GDT'sini kur + yukle (loader GDT yerine)
void tss_init(void);        // TSS'yi doldur + LTR (gdt_init sonrasi)
int gdt_selfcheck(void);    // 0=saglam (sgdt limit + TR okuma)
uint16_t tss_selector(void);
void tss_set_esp0(uint32_t esp); /* Faz 7.3: gorev-basina cekirdek yigini (ring-gecis hedefi) */
#endif
