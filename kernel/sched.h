#ifndef NOVA_SCHED_H
#define NOVA_SCHED_H
#include <stdint.h>
/* Arastirma dayanagi: preemption (dis scheduler, en ayricalikli halka),
   RR (esit dilim, dairesel), MLFQ (cok kuyruk — v1.0), spinlock (tek CPU'da cli/sti). */
#define SCHED_MAX 8
#define SCHED_PRIO 4
void sched_init(void);
int thread_create(void (*func)(void*), void *arg, uint8_t prio, uint32_t budget);
void thread_exit(void);
void thread_yield(void);
void thread_sleep(uint32_t ticks);
int thread_cancel(int id);
int thread_cancelled(void);
void sched_tick(void);          /* IRQ0'dan cagrilir (EOI'dan ONCE) */
int sched_selfcheck(void);     /* 0 = saglam */
uint32_t sched_switches(void);
void sched_entry(void);         /* trampolin hedefi (C) */
extern void ctx_switch(uint32_t *old_esp_slot, uint32_t new_esp);
#endif
