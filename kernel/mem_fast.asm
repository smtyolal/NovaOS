; NovaOS v0.4 — hizli bellek rutinleri (rep movs/stos)
[bits 32]
global memcpy_fast
global memset_fast
global memcmp_fast
section .text
; void *memcpy_fast(dst, src, n) — cdecl: [esp+4]=dst [esp+8]=src [esp+12]=n
memcpy_fast:
  push edi
  push esi
  mov edi, [esp+12]
  mov esi, [esp+16]
  mov ecx, [esp+20]
  mov eax, edi
  shr ecx, 2
  jz .tail
  cld
  rep movsd
.tail:
  mov ecx, [esp+20]
  and ecx, 3
  jz .done
  rep movsb
.done:
  pop esi
  pop edi
  ret
; void *memset_fast(dst, c, n)
memset_fast:
  push edi
  mov edi, [esp+8]
  mov eax, [esp+12]
  and eax, 0xFF
  imul eax, eax, 0x01010101
  mov ecx, [esp+16]
  mov edx, edi
  shr ecx, 2
  jz .tail
  cld
  rep stosd
.tail:
  mov ecx, [esp+16]
  and ecx, 3
  jz .done
  rep stosb
.done:
  mov eax, edx
  pop edi
  ret
; int memcmp_fast(a, b, n) — 0 esit
memcmp_fast:
  push edi
  push esi
  mov esi, [esp+12]
  mov edi, [esp+16]
  mov ecx, [esp+20]
  xor eax, eax
  cld
  repe cmpsb
  je .eq
  mov eax, 1
  ja .done
  neg eax
  jmp .done
.eq:
  xor eax, eax
.done:
  pop esi
  pop edi
  ret
