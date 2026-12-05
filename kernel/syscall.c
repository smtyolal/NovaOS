/* NovaOS Faz 7.1 — syscall dagitici + isaretci dogrulama (fail-closed) */
/* Faz 7.2: SYS_EXIT CPL-duyarli — CPL0'dan 0 doner; CPL3'ten USER_EXIT_MAGIC
   doner (stub saved_kernel_esp'e doner, user_call cagrisina ret). */
#include "syscall.h"
#include "user.h"
#include "ui/nova_console.h"
void serial_put(char c);
uint32_t pit_get_ticks(void);
void thread_yield(void);

/* Kullanci isaretcisi kurali: [0x1000, 0x90000) icinde, tasma yok, tavan 8KB.
   Yasak: ilk sayfa (IVT/BIOS) + paging yapilari [0x9000,0xB000).
   Gerekce: OSDev System_Calls "validate every user pointer" + 8KB shell/dosya
   tavanlariyla ayni sinir (tasma dusurme disiplini). */
int syscall_ptr_ok(uint32_t ptr, uint32_t len){
  if(len==0 || len>8192u) return 0;
  if(ptr<0x1000u) return 0;
  uint32_t end = ptr+len;
  if(end<ptr) return 0;             /* tasma */
  if(end>0x90000u) return 0;        /* yigin ustu/UST bellek disi */
  /* paging yapilariyla cakisma (0x9000 PDE, 0xA000 PT): bilgi sizintisini onler */
  if(ptr<0xB000u && end>0x9000u) return 0;
  return 1;
}

int32_t syscall_dispatch(uint32_t num, uint32_t a, uint32_t b, uint32_t c){
  (void)c;
  switch(num){
    case SYS_WRITE: {
      uint32_t ptr=a, len=b;
      if(!syscall_ptr_ok(ptr, len)) return SYSCALL_EFAULT;
      const char *p=(const char*)ptr;
      for(uint32_t i=0;i<len;i++){
        char ch=p[i];
        /* ham bayt disiplini: cat ile ayni — kontrol disi -> '.', NUL -> ' ' */
        if(ch=='\n'||ch=='\r'||ch=='\t'||(ch>=32&&ch<127)){ nova_console_put(ch); serial_put(ch); }
        else if(ch==0){ nova_console_put(' '); serial_put(' '); }
        else { nova_console_put('.'); serial_put('.'); }
      }
      return (int32_t)len;
    }
    case SYS_YIELD:
      thread_yield();
      return 0;
    case SYS_TICKS:
      return (int32_t)pit_get_ticks();
    case SYS_EXIT:
      if((syscall_caller_cs&3u)==3u) return (int32_t)USER_EXIT_MAGIC;
      return 0;  /* CPL0 iskelet */
    default:
      return SYSCALL_INVAL;
  }
}

/* int 0x80 uzerinden uctan uca dogrulama (CPL0'dan cagri — DPL3 kapisi izin verir) */
int syscall_selfcheck(void){
  int32_t r=0;
  /* 1) dogrudan dispatch: gecerli yazma 3 bayt */
  {
    static char msg[3]={'O','K','\n'};
    r = syscall_dispatch(SYS_WRITE, (uint32_t)msg, 3, 0);
    if(r!=3) return 1;
  }
  /* 2) bozuk isaretci reddedilmeli */
  if(syscall_dispatch(SYS_WRITE, 0, 10, 0)!=SYSCALL_EFAULT) return 2;
  if(syscall_dispatch(SYS_WRITE, 0x9000u, 16, 0)!=SYSCALL_EFAULT) return 3;
  /* 3) bilinmeyen numara */
  if(syscall_dispatch(99, 0, 0, 0)!=SYSCALL_INVAL) return 4;
  /* 4) gercek int 0x80 kapisi: SYS_TICKS */
  {
    int32_t t=0;
    __asm__ volatile("int $0x80":"=a"(t):"a"(SYS_TICKS),"b"(0),"c"(0),"d"(0):"memory");
    /* tick sayaci acilis sonrasi >=0; kapı calisiyorsa donus EAX korunur (negatif degil) */
    if(t<0) return 5;
  }
  /* 5) int 0x80 uzerinden yazma (1 bayt) */
  {
    static char ch='.';
    int32_t w=0;
    __asm__ volatile("int $0x80":"=a"(w):"a"(SYS_WRITE),"b"((uint32_t)&ch),"c"(1),"d"(0):"memory");
    if(w!=1) return 6;
  }
  return 0;
}
