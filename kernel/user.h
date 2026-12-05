// NovaOS Faz 7.2 — ring3 demo (tek seferlik gidis-donus, CPL0 duzleminde test)
// Arastirma: OSDev Getting_to_Ring_3 + Intel SDM C3 (iret cercevesi, TSS.esp0).
// Yontem: user_call(entry, user_esp) iret ile CPL3'e iner (SS=0x20, CS=0x18, IF=1).
//   Kullanci kodu SYS_WRITE + SYS_EXIT cagirir; EXIT ring3'ten gelirse stub
//   saved_kernel_esp'e doner (user_call'in cagrisina ret) — sched degisikligi yok.
// Sinir: tek demo gorevi; kesinti sirasinda CPU TSS.esp0 (0x90000) yiginini kullanir.
//   Cok-gorevli ring3 + gorev-basina cekirdek yigini + sayfa yalitimi Faz 7.3/8.
#ifndef NOVA_USER_H
#define NOVA_USER_H
#include <stdint.h>
extern uint32_t saved_kernel_esp;   /* user_call <-> syscall_stub donus koprusu */
extern uint32_t syscall_caller_cs;  /* stub'un yakaladigi cagiran CS */
#define USER_EXIT_MAGIC 0xE517u
void user_call(uint32_t entry, uint32_t user_esp);  /* asm (user.asm) */
int user_demo(void);  /* 0=basari: ELF kur+yukle+ring3 gidis-donus, RING3 OK yazilir */
/* Faz 7.3 — cok-gorevli ring3 (isbirlikci, yalitli): her gorev kendi kod
   penceresinde (64KB dilim) + kendi yigin sayfasinda + gorev-basina cekirdek
   yigininda kosar. Kosarken yalnizca kendi sayfalari U/S; digerleri supervisor
   (yanlis erisim fault). Kullanim: spawn x N, sonra run_all. */
#define NOVA_USER_MAX_TASKS 3
int user_task_spawn(const uint8_t msg9[9]); /* >=0 gorev kimligi, negatif=hata */
int user_tasks_run(void);  /* 0=tumu DONE; negatif=ilk ariza */
int user_tasks_done(void); /* DONE sayisi */
void user_tasks_reset(void);
#endif
