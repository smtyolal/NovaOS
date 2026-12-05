; NovaOS v0.5 — baglam degistirme (arastirma: software context switch, pushad+esp)
; Faz 5 kapsami: ayni ayricalik (ring0) -> TSS GEREKMEZ (TSS ic-halka yiginlari ring
; gecisinde lazim; Faz 7'de eklenecek). Yeni gorev sti ile baslar (yoksa IF=0 kalir,
; preemption hic calismaz — kritik).
[bits 32]
global ctx_switch
global sched_trampoline
extern sched_entry
section .text
; void ctx_switch(uint32_t *old_slot, uint32_t new_esp)
ctx_switch:
  pushad                    ; 8x4 = 32 bayt
  mov eax, [esp+36]         ; old_slot
  mov [eax], esp            ; su anki esp'yi kaydet
  mov esp, [esp+40]         ; yeni esp
  popad
  ret
sched_trampoline:
  cld
  sti                       ; yeni gorev kesmeler ACIK baslar (sart!)
  call sched_entry
  cli
.hang:
  hlt
  jmp .hang
