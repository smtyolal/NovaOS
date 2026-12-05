/* NovaOS Faz 7.2 — ring3 demo surucusu (ELF + gidis-donus) */
#include "user.h"
#include "elf.h"
#include "syscall.h"
uint32_t saved_kernel_esp = 0;
uint32_t syscall_caller_cs = 0;
/* ring3 kullanici kodu (32-bit makine kodu):
   write(0x5010, 9) -> "RING3 OK\n"; exit; ulasilamaz jmp$ (emniyet) */
static const uint8_t ucode[] = {
  0xB8,0x01,0x00,0x00,0x00,  /* mov eax,1 (SYS_WRITE) */
  0xBB,0x1F,0x00,0x05,0x00,  /* mov ebx,0x5001F (msg = yuk+31) */
  0xB9,0x09,0x00,0x00,0x00,  /* mov ecx,9 */
  0xBA,0x00,0x00,0x00,0x00,  /* mov edx,0 */
  0xCD,0x80,                /* int 0x80 */
  0xB8,0x04,0x00,0x00,0x00,  /* mov eax,4 (SYS_EXIT) */
  0xCD,0x80,                /* int 0x80 */
  0xEB,0xFE                 /* jmp $ (exit donmezse) */
};
static const uint8_t umsg[9]={'R','I','N','G','3',' ','O','K','\n'};
int user_demo(void){
  static uint8_t img[256];
  uint32_t ilen=0, entry=0;
  /* yuk: kod + mesaj tek PT_LOAD (40 bayt) */
  static uint8_t pay[40];
  for(unsigned i=0;i<sizeof(ucode);i++) pay[i]=ucode[i];
  for(unsigned i=0;i<sizeof(umsg);i++) pay[sizeof(ucode)+i]=umsg[i];
  if(elf_build(img, sizeof(img), USER_IMG, pay, sizeof(pay), &ilen)!=0) return 1;
  if(elf_load(img, ilen, &entry)!=0) return 2;
  if(entry!=USER_IMG) return 3;
  /* mesaj yerlesmis mi? (ucode ebx=0x5010 -> pay+31) */
  {
    volatile uint8_t *m=(volatile uint8_t*)(USER_IMG+sizeof(ucode));
    for(unsigned i=0;i<sizeof(umsg);i++) if(m[i]!=umsg[i]) return 4;
  }
  user_call(entry, USER_STACK_TOP);  /* ring3'e in, SYS_EXIT ile don */
  return 0;
}

/* Faz 7.3 — gorev tablosu: pencere dilimi + yigin tepesi + cekirdek yigini.
   Kod pencereleri [0x40000,0x78000) icinde 64KB dilimler; yiginlar 1'er sayfa
   (asagidan: 0x78000, 0x77000, 0x76000). Cakisma YOK (dilimler + yiginlar ayri).
   Cekirdek yiginlari 1KB BSS (yalnizca CPL3->0 gecisinde kullanilir). */
struct nova_utask {
  uint8_t durum;  /* 0=bos, 1=hazir, 2=bitti */
  uint32_t taban; /* kod penceresi */
  uint32_t yigin; /* kullanici yigin tepesi */
};
static struct nova_utask utasks[NOVA_USER_MAX_TASKS];
static uint32_t ukstack[NOVA_USER_MAX_TASKS][256];
void paging_map_user(uint32_t, uint32_t);
void paging_map_supervisor(uint32_t, uint32_t);
void tss_set_esp0(uint32_t);

void user_tasks_reset(void){
  for(int i = 0; i < NOVA_USER_MAX_TASKS; i++) utasks[i].durum = 0;
}

int user_task_spawn(const uint8_t msg9[9]){
  static uint8_t img[256];
  uint32_t ilen = 0, entry = 0, taban;
  static uint8_t pay[40];
  int id = -1;
  if(!msg9) return -1;
  for(int i = 0; i < NOVA_USER_MAX_TASKS; i++)
    if(utasks[i].durum == 0){ id = i; break; }
  if(id < 0) return -2;  /* gorev yuvasi dolu */
  taban = 0x40000u + (uint32_t)id * 0x10000u;
  /* yuk: ayni ucode, ancak EBX = taban+31 (mesaj adresi) */
  for(unsigned i = 0; i < sizeof(ucode); i++) pay[i] = ucode[i];
  {
    uint32_t m = taban + (uint32_t)sizeof(ucode);
    pay[6] = (uint8_t)(m & 0xFFu);
    pay[7] = (uint8_t)((m >> 8) & 0xFFu);
    pay[8] = (uint8_t)((m >> 16) & 0xFFu);
    pay[9] = (uint8_t)((m >> 24) & 0xFFu);
  }
  for(unsigned i = 0; i < 9; i++) pay[sizeof(ucode) + i] = msg9[i];
  if(elf_build(img, sizeof(img), taban, pay, sizeof(pay), &ilen) != 0) return -3;
  if(elf_load(img, ilen, &entry) != 0) return -4;
  if(entry != taban) return -5;
  utasks[id].durum = 1;
  utasks[id].taban = taban;
  utasks[id].yigin = USER_STACK_TOP - (uint32_t)id * 0x1000u;
  return id;
}

int user_tasks_done(void){
  int n = 0;
  for(int i = 0; i < NOVA_USER_MAX_TASKS; i++)
    if(utasks[i].durum == 2) n++;
  return n;
}

/* Sirali kostur: her gorev kosmasi sirasinda SADECE kendi sayfalari U/S
   (kod ilk sayfasi + yigin sayfasi); diger dilimler supervisor'a cekilir.
   TSS.esp0 o gorevin cekirdek yiginina cevrilir. Donus: 0=tumu bitti. */
int user_tasks_run(void){
  int i, j;
  for(i = 0; i < NOVA_USER_MAX_TASKS; i++){
    if(utasks[i].durum != 1) continue;
    /* once tum dilimleri kapat (yalitim), sonra kosani ac */
    for(j = 0; j < NOVA_USER_MAX_TASKS; j++){
      uint32_t t = 0x40000u + (uint32_t)j * 0x10000u;
      paging_map_supervisor(t, 0x1000u);
      paging_map_supervisor(USER_STACK_TOP - (uint32_t)j * 0x1000u - 0x1000u, 0x1000u);
    }
    paging_map_user(utasks[i].taban, 0x1000u);
    paging_map_user(utasks[i].yigin - 0x1000u, 0x1000u);
    tss_set_esp0((uint32_t)&ukstack[i][256]);
    user_call(utasks[i].taban, utasks[i].yigin);
    utasks[i].durum = 2;
  }
  /* eski duzene don: demo penceresi acik + esp0 ana yigin */
  paging_map_user(USER_IMG, USER_IMG_SIZE);
  paging_map_user(USER_STACK_TOP - USER_STACK_SIZE, USER_STACK_SIZE);
  tss_set_esp0(0x90000u);
  for(i = 0; i < NOVA_USER_MAX_TASKS; i++)
    if(utasks[i].durum == 1) return -6;
  return 0;
}
