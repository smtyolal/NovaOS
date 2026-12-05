; NovaOS Faz 7.2 — ring3'e inis (iret cercevesi)
; user_call(entry, user_esp): CPL0'dan cagrilir, iret ile CPL3'e gecer.
; Donus: kullanici SYS_EXIT yaparsa syscall_stub saved_kernel_esp'e doner
; (bu fonksiyonun cagrisina ret). Normal akista buraya dusulmez.
[bits 32]
global user_call
extern saved_kernel_esp
user_call:
  mov eax, [esp+4]        ; entry
  mov ecx, [esp+8]        ; user_esp
  mov [saved_kernel_esp], esp  ; cekirdek esp (ret adresini gosterir)
  mov edx, 0x20
  mov ds, dx
  mov es, dx
  mov fs, dx
  mov gs, dx
  push dword 0x20         ; SS (DPL3 veri)
  push ecx                ; ESP (kullanici yigini)
  pushfd                  ; EFLAGS
  or dword [esp], 0x200   ; IF=1 (zamanlayici calismaya devam eder)
  push dword 0x18         ; CS (DPL3 kod)
  push eax                ; EIP (entry)
  iret                    ; -> ring3
