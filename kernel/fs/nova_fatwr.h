// NovaOS FAT yazma — tek dosya olusturma (Faz 10.3, fail-closed)
// Katman: kernel/fs. Kullandiklari: fat.h + ata.h + nova_vfs.h (vol yapisi).
//   YASAK: ekrana yazma, panic, global tampon (cagiran verir).
// Guc-kesintisi sirasi: ONCE veri sektorleri, SONRA FAT kopyalari,
//   EN SON dizin girdisi. Arada kesinti = yetim zincir (v2.0 chkdsk);
//   yari dizin girdisi ASLA yazilmaz (atomik gorunum).
// Tavanlar: tek dosya 8KB (VFS ile ayni), kok dizin + salt kok (alt dizine
//   yazma YOK — okuma yolu nova_path.c'de). Uzerine yazma YOK (EXISTS doner).
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/DOSYA-SISTEMI.md Faz 10.3.
#ifndef NOVA_FS_NOVA_FATWR_H
#define NOVA_FS_NOVA_FATWR_H
#include <stdint.h>
#include "nova_vfs.h"

#define NOVA_FATWR_MAX_FILE 8192u   /* tek dosya tavani (VFS ile ayni) */

enum {
  NOVA_FATWR_OK = 0,
  NOVA_FATWR_ERR_NOFS = 1,     /* volum takili degil */
  NOVA_FATWR_ERR_BADNAME = 2,  /* 8.3 disi ad */
  NOVA_FATWR_ERR_TOOLARGE = 3, /* 8KB tavan asimi */
  NOVA_FATWR_ERR_EXISTS = 4,   /* ayni ad kokte var */
  NOVA_FATWR_ERR_NOSPACE = 5,  /* bos kume veya bos dizin yuvasi yok */
  NOVA_FATWR_ERR_IO = 6
};

/* Kok dizine tek dosya yazar. sec: cagiranin 512B karalamasi;
   fat_cache: cagiranin (>= fat_secs*512B) FAT onbellegi. */
int nova_fatwr_write(nova_vfs_t *v, uint8_t sec[512],
                     uint8_t *fat_cache, uint32_t fat_cache_secs,
                     const char *name,
                     const uint8_t *data, uint32_t len);
const char *nova_fatwr_err_name(int code);
#endif
