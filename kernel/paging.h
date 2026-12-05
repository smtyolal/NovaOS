#ifndef NOVA_PAGING_H
#define NOVA_PAGING_H
#include <stdint.h>
void paging_init(void);       /* kimlik esleme 0-4MB + PG + WP */
void paging_lock_code(void);  /* kod sayfalarini salt-okunur yap (W^X-lite) */
void paging_map_user(uint32_t start, uint32_t size); /* U/S biti ac (ring3 demo araligi) */
void paging_map_supervisor(uint32_t start, uint32_t size); /* Faz 7.3: U/S bitini kapat (gorev yalitimi) */
int paging_active(void);
uint32_t paging_pt_entry(unsigned vaddr);
#endif
