// NovaOS Faz 7.2 — ELF32 yukleyici iskeleti (salt-okunur, fail-closed)
// Arastirma: OSDev ELF + Getting_to_Ring_3 + Intel SDM C3.
// Kurallar: yalnizca 32-bit LE EXEC i386; PHDR<=8; PT_LOAD p_filesz<=p_memsz,
//   memsz<=64KB; yukleme penceresi SADECE [0x40000,0x78000) (cekirdek/heap/yigin disi);
//   entry yuklenen RX parcasi icinde olmali. Bozukta yukleme YOK, 0 doner.
#ifndef NOVA_ELF_H
#define NOVA_ELF_H
#include <stdint.h>
#define USER_IMG 0x50000u        /* ring3 demo imaji (1 sayfa) */
#define USER_IMG_SIZE 0x1000u
#define USER_STACK_TOP 0x78000u  /* ring3 demo yigini (1 sayfa, asagi buyur) */
#define USER_STACK_SIZE 0x1000u
#define ELF_LOAD_MIN 0x40000u    /* yukleme penceresi (bos alan) */
#define ELF_LOAD_MAX 0x78000u
#define ELF_EENTRY_OK 0
struct __attribute__((packed)) elf32_ehdr {
  uint8_t magic[4]; uint8_t cls, data, ver, abi;
  uint8_t pad[8]; uint16_t type, mach; uint32_t ver2;
  uint32_t entry, phoff, shoff; uint32_t flags;
  uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};
struct __attribute__((packed)) elf32_phdr {
  uint32_t type, offset, vaddr, paddr, filesz, memsz, flags, align;
};
/* 0=saglam; negatif=hata kodu */
int elf_check(const void *buf, uint32_t len);
/* 0=basari + *entry_out giris; negatif=hata. PT_LOAD'lari kopyalar, BSS'i sifirlar. */
int elf_load(const void *buf, uint32_t len, uint32_t *entry_out);
/* demo ELF kur (vaddr + yuk): 0=basari, buf'a yazar, *len_out doldurur */
int elf_build(void *buf, uint32_t cap, uint32_t vaddr,
              const void *payload, uint32_t payload_len, uint32_t *len_out);
int elf_selfcheck(void);  /* 0=saglam (kur+denetle+yukle+dogrula+negatifler) */
#endif
