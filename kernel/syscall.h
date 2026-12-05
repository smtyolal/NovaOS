// NovaOS Faz 7.1 — int 0x80 syscall iskeleti (CPL=0'de kurulu, ring3'e hazir)
// Arastirma: OSDev System_Calls/Getting_to_Ring_3 + Intel SDM C3 (117 kaynak).
// Kararlar: kapı DPL3 (attr 0xEE) simdiden — CPL0'dan da cagrilabilir, ring3'te de calisir.
//   Parametreler yazmaclarda (EAX=num, EBX/ECX/EDX=args), donus EAX'ta.
//   Kullanci isaretcisi ASLA guvenilmez: uzunluk tavani + tasma + yasak bolge denetimi.
//   CPL3->0 geciste CPU TSS.esp0/ss0 yiginina gecer (gdt.c: 0x90000/0x10) — bu yuzden
//   TSS Faz 7.0'da kurulmustu. Su an CPL0'dayiz: yigin degisimi olmaz, test guvenli.
#ifndef NOVA_SYSCALL_H
#define NOVA_SYSCALL_H
#include <stdint.h>
#define SYS_WRITE 1u   /* write(fd, buf, len) — fd su an yoksayilir (vga+serial) */
#define SYS_YIELD 2u   /* sched yield */
#define SYS_TICKS 3u   /* pit_get_ticks */
#define SYS_EXIT  4u   /* CPL0: 0 doner; CPL3: user_call'a donus (USER_EXIT_MAGIC) */
#define SYSCALL_EFAULT (-1)
#define SYSCALL_INVAL  (-2)
int syscall_ptr_ok(uint32_t ptr, uint32_t len);
int32_t syscall_dispatch(uint32_t num, uint32_t a, uint32_t b, uint32_t c);
int syscall_selfcheck(void);  /* 0=saglam (dispatch + int 0x80 kapisi) */
extern void syscall_stub(void);
#endif
