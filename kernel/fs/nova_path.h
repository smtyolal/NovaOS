// NovaOS yol cozucu — alt dizin + `/dergi/not.txt` (Faz 10.4, salt-okunur)
// Katman: kernel/fs. Kullandiklari: nova_vfs (pompa) + fat.h + ata.h.
//   YASAK: ekrana yazma, panic, global tampon, yazma.
// Kurallar: derinlik <=8, bilesen <=12 karakter; "." yoksayilir, ".." kokten
//   yukari cikamaz (kacis denemesi ERR_ESCAPE, disk okumadan ONCE reddedilir).
// Dizin zincir yuruyusu tek kaynak: nova_vfs_pump_chain (ikiz zincir kodu YOK).
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/DOSYA-SISTEMI.md Faz 10.4.
#ifndef NOVA_FS_NOVA_PATH_H
#define NOVA_FS_NOVA_PATH_H
#include <stdint.h>
#include "nova_vfs.h"

#define NOVA_PATH_DEPTH_MAX 8     /* yol derinlik tavani */
#define NOVA_PATH_COMP_MAX 12     /* bilesen uzunluk tavani (8.3 + nokta) */

enum {
  NOVA_PATH_ERR_ESCAPE = 8,  /* kokten yukari cikma denemesi (0-7: NOVA_VFS_* ile ayni) */
  NOVA_PATH_ERR_NOTDIR = 9  /* listeleme hedefi dizin degil */
};

/* Yolu coz: out dosya/dizin bilgisiyle dolar (dizinse attr&0x10).
   Bos/"kok" yolu ("", "/") kok dizini dondurur (cluster=0, size=0). */
int nova_path_open(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path, nova_vfs_file_t *out);
/* Yoldaki dizini listele (kok icin "" veya "/"). */
int nova_path_list(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path,
                   nova_vfs_file_t *out, int cap, int *nfound);
/* Yoldaki dosyayi akisli oku (dizinse ISDIR). */
int nova_path_read_stream(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path,
                   nova_vfs_sink_fn sink, void *ctx, uint32_t *out_len);
/* Yoldaki dosyayi tampona oku. */
int nova_path_read(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path,
                   uint8_t *out, uint32_t out_cap, uint32_t *out_len);
const char *nova_path_err_name(int code);
#endif
