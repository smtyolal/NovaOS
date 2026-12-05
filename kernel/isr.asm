; NovaOS v0.3 — kesme stub'ları (32-bit)
; Derleme: nasm -f elf32 kernel/isr.asm -o out/isr.o
[bits 32]
global idt_load
global fault_stub
global irq0_stub
global irq1_stub
global syscall_stub
extern isr_fault
extern irq0_handler
extern irq1_handler
extern syscall_dispatch
extern syscall_caller_cs
extern saved_kernel_esp

idt_load:
  mov eax, [esp+4]
  lidt [eax]
  ret

; Ortak çerçeve makrosu yerine açık yazım (okunabilirlik için):
fault_stub:
  pusha
  push ds
  push es
  push fs
  push gs
  mov ax, 0x10
  mov ds, ax
  mov es, ax
  call isr_fault
  pop gs
  pop fs
  pop es
  pop ds
  popa
  hlt
  jmp fault_stub

irq0_stub:
  pusha
  push ds
  push es
  push fs
  push gs
  mov ax, 0x10
  mov ds, ax
  mov es, ax
  call irq0_handler
  pop gs
  pop fs
  pop es
  pop ds
  popa
  iret

irq1_stub:
  pusha
  push ds
  push es
  push fs
  push gs
  mov ax, 0x10
  mov ds, ax
  mov es, ax
  call irq1_handler
  pop gs
  pop fs
  pop es
  pop ds
  popa
  iret

; Faz 7.1 int 0x80: EAX=num, EBX/ECX/EDX=args, donus EAX.
; Cerceve: pusha+segment, C'ye (num,a,b,c) gec, donusu pusha'daki EAX yuvasına yaz.
syscall_stub:
  pusha
  push ds
  push es
  push fs
  push gs
  mov ax, 0x10
  mov ds, ax
  mov es, ax
  ; pusha duzeni (segment pushlarindan once): [esp+16]=EBX [esp+20]=EDX [esp+24]=ECX [esp+28]=EAX
  ; segment pushlari +16 kaydirir: EAX yuvasi [esp+44], EBX [esp+32], ECX [esp+40], EDX [esp+36]
  ; kesilen cerceve [esp+48]'de baslar: EIP+48, CS+52 (CPL3'ten gelisse +ESP/SS de var)
  mov eax, [esp+52]   ; cagiran CS (CPL tespiti icin; dispatch SYS_EXIT'te okur)
  mov [syscall_caller_cs], eax
  mov eax, [esp+44]   ; num (EAX)
  mov ebx, [esp+32]   ; a (EBX)
  mov ecx, [esp+40]   ; b (ECX)
  mov edx, [esp+36]   ; c (EDX)
  push edx
  push ecx
  push ebx
  push eax
  call syscall_dispatch
  add esp, 16
  cmp eax, 0xE517      ; ring3 SYS_EXIT sihiri: user_call'in cagrisina don
  jne .sys_normal
  mov esp, [saved_kernel_esp]
  ret
.sys_normal:
  mov [esp+44], eax   ; donus degeri -> popa sonrasi EAX
  pop gs
  pop fs
  pop es
  pop ds
  popa
  iret
