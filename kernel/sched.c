/* NovaOS v0.5 — oncelikli RR + butce + uyku + iptal (preemptif, ring0).
   Tasarim kararlari (arastirma):
   - Preemption disaridan: PIT IRQ0 sched_tick cagirir; gorevlerin isbirligi gerekmez.
   - RR: ayni oncelikte dairesel esit dilim (quantum = 8-prio*2 tick).
   - Butce: ajan altyapisi icin deterministik calisma tavani; bitince park (oldurmez).
   - Iptal: bayrak + uykudan uyandirma; zorla oldurme YOK (kaynak sizintisi/kilit riski).
   - EOI sirasi: pit.c'de sched_tick EOI'dan ONCE; her IRQ'nun EOI'si, kesilen gorev
     devam edince calisir (cift-EOI yok, eksik-EOI yok).
   - Tek CPU: paylasilan kuyruk IF-korumali kritik bolge ile korunur (pushf/cli/popf;
     cagiranin IF'si korunur; erken sti ile PIT yarisini onler. SMP'de spinlock — yol haritasi).
   - Guvenlik: slot0 (ana) asla DONE olmaz; pick() her zaman calisir bir gorev dondurur. */
#include "sched.h"
#define STK_TOP0 0x80000u
#define STK_SZ 0x1000u
#define CANARY 0x5A5A5A5Au
enum { T_FREE=0, T_READY, T_RUN, T_SLEEP, T_DONE };
struct tcb {
  uint32_t esp, stack_top;
  void (*func)(void*);
  void *arg;
  uint8_t prio, state, cancel;
  uint8_t _pad;
  uint32_t budget, used, slice, sleep_until, id;
};
static struct tcb tasks[SCHED_MAX];
static int cur = -1;
static int nrun = 0;
static uint32_t next_id = 1, nswitch = 0;
extern void pic_send_eoi(uint8_t);
extern uint32_t pit_get_ticks(void);
static uint32_t quantum(uint8_t p){ return 8u - (uint32_t)p*2u; } /* 8,6,4,2 */
/* IF-korumali kilit: cagiranin kesme durumunu bozmaz (erken sti hatasini onler) */
static inline void lock_enter(void){ __asm__ volatile("pushf; cli":::"memory"); }
static inline void lock_exit(void){ __asm__ volatile("popf":::"memory"); }
void sched_init(void){
  for(int i=0;i<SCHED_MAX;i++){ tasks[i].state=T_FREE; tasks[i].esp=0; }
  /* ana gorev (kmain) slot 0: esp ilk switch'te doldurulur */
  tasks[0].state=T_RUN; tasks[0].prio=0; tasks[0].id=next_id++;
  tasks[0].stack_top=0x90000u; tasks[0].func=0; tasks[0].arg=0;
  tasks[0].slice=8u; tasks[0].budget=0; tasks[0].used=0;
  cur=0; nrun=1;
}
int thread_create(void (*func)(void*), void *arg, uint8_t prio, uint32_t budget){
  if(!func || prio>=SCHED_PRIO) return -1;
  int slot=-1;
  lock_enter();
  for(int i=1;i<SCHED_MAX;i++) if(tasks[i].state==T_FREE){ slot=i; break; }
  if(slot<0){ lock_exit(); return -1; }
  uint32_t top = STK_TOP0 - (uint32_t)slot*STK_SZ;
  *(volatile uint32_t*)(top-STK_SZ) = CANARY;
  uint32_t esp = top - 36u;
  volatile uint32_t *s = (volatile uint32_t*)esp;
  for(int k=0;k<8;k++) s[k]=0;
  extern void sched_trampoline(void);
  s[8] = (uint32_t)sched_trampoline;
  struct tcb *t=&tasks[slot];
  t->esp=esp; t->stack_top=top; t->func=func; t->arg=arg;
  t->prio=prio; t->state=T_READY; t->cancel=0;
  t->budget=budget; t->used=0; t->slice=quantum(prio);
  t->sleep_until=0; t->id=next_id++;
  nrun++;
  lock_exit();
  return (int)t->id;
}
void thread_exit(void){
  lock_enter();
  tasks[cur].state=T_DONE; nrun--;
  lock_exit();
  thread_yield();
  for(;;){ __asm__ volatile("hlt"); }
}
void thread_yield(void){
  lock_enter();
  tasks[cur].slice=0;
  sched_tick();
  lock_exit();
}
void thread_sleep(uint32_t ticks){
  lock_enter();
  tasks[cur].sleep_until = pit_get_ticks()+ticks;
  tasks[cur].state=T_SLEEP;
  lock_exit();
  thread_yield();
}
int thread_cancel(int id){
  int r=-1;
  lock_enter();
  for(int i=0;i<SCHED_MAX;i++) if(tasks[i].state!=T_FREE && (int)tasks[i].id==id){
    tasks[i].cancel=1;
    if(tasks[i].state==T_SLEEP) tasks[i].state=T_DONE;
    /* RUN gorev: bayrak yeterli, isbirlikci cikis thread_cancelled() ile */
    r=0; break;
  }
  lock_exit();
  return r;
}
int thread_cancelled(void){ return tasks[cur].cancel; }
uint32_t sched_switches(void){ return nswitch; }
static int pick(void){
  uint32_t now = pit_get_ticks();
  for(int i=0;i<SCHED_MAX;i++){
    if(tasks[i].state==T_SLEEP && (int32_t)(now-tasks[i].sleep_until)>=0) tasks[i].state=T_READY;
    /* butce asimi: slot0 (ana, budget=0) asla etkilenmez; biten park (DONE) */
    if(tasks[i].state!=T_FREE && tasks[i].state!=T_DONE && tasks[i].budget && tasks[i].used>=tasks[i].budget){
      if(i!=0) tasks[i].state=T_DONE;
    }
  }
  for(int p=0;p<SCHED_PRIO;p++){
    int start = (cur+1)%SCHED_MAX, idx=-1;
    for(int k=0;k<SCHED_MAX;k++){
      int i=(start+k)%SCHED_MAX;
      if(tasks[i].state==T_READY && tasks[i].prio==(uint8_t)p){ idx=i; break; }
    }
    if(idx>=0) return idx;
  }
  if(tasks[cur].state==T_RUN) return cur;
  for(int i=0;i<SCHED_MAX;i++) if(tasks[i].state==T_READY) return i;
  /* hic READY yok: calisir gorevi koru; yoksa ana goreve don (slot0 asla DONE olmaz) */
  if(tasks[0].state==T_RUN || tasks[0].state==T_READY) return 0;
  for(int i=0;i<SCHED_MAX;i++) if(tasks[i].state==T_RUN) return i;
  return 0;
}
void sched_tick(void){
  if(cur<0) return;
  struct tcb *c=&tasks[cur];
  if(c->state==T_RUN){ c->used++; if(c->slice>0) c->slice--; }
  int nxt = (c->slice==0 || c->state!=T_RUN) ? pick() : cur;
  if(nxt<0||nxt==cur){
    if(tasks[cur].state!=T_RUN && nxt==cur){ int n2=pick(); if(n2!=cur) nxt=n2; }
    if(nxt==cur){ if(tasks[cur].slice==0) tasks[cur].slice=quantum(tasks[cur].prio); return; }
  }
  if(tasks[cur].state==T_RUN) tasks[cur].state=T_READY;
  tasks[nxt].state=T_RUN;
  if(tasks[nxt].slice==0) tasks[nxt].slice=quantum(tasks[nxt].prio);
  int prev=cur; cur=nxt; nswitch++;
  ctx_switch(&tasks[prev].esp, tasks[nxt].esp);
}
void sched_entry(void){
  int me=cur;
  void (*f)(void*)=tasks[me].func; void *a=tasks[me].arg;
  if(f) f(a);
  thread_exit();
}
int sched_selfcheck(void){
  if(cur!=0 && tasks[cur].state!=T_RUN) return 1;
  for(int i=1;i<SCHED_MAX;i++){
    if(tasks[i].state==T_FREE) continue;
    uint32_t top = STK_TOP0-(uint32_t)i*STK_SZ;
    if(tasks[i].stack_top!=top) return 2;
    if(*(volatile uint32_t*)(top-STK_SZ)!=CANARY) return 3;
    if(tasks[i].prio>=SCHED_PRIO) return 4;
  }
  /* ana gorev denetimi: asla DONE/FREE olmamali */
  if(tasks[0].state==T_FREE || tasks[0].state==T_DONE) return 5;
  return 0;
}
