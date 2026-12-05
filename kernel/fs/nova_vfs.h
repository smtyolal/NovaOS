// NovaOS VFS — ince dosya sistemi bagdastirici (salt-okunur, fail-closed)
// Katman: kernel/fs. Kullandiklari: fat.h + ata.h. YASAK: vga/serial cagrisi,
//   global tampon (cagiran verir), bellek ayirma.
// Gerekce + sinirlar: docs/DOSYA-SISTEMI.md. Adlandirma: docs/ADLANDIRMA.md.
#ifndef NOVA_FS_NOVA_VFS_H
#define NOVA_FS_NOVA_VFS_H
#include <stdint.h>
#include "../fat.h"

#define NOVA_VFS_MAX_FILE 8192u    /* tek dosya tavani (kmain cat ile ayni) */
#define NOVA_VFS_MAX_DIRENT 64u    /* listeleme tavani */
#define NOVA_VFS_MAX_CHAIN 4096u  /* kume zinciri tavani (fat.c ile ayni) */
#define NOVA_VFS_FAT_SECS_MAX 32u /* FAT onbellegi tavani (16KB) */

enum {
  NOVA_VFS_OK = 0,
  NOVA_VFS_ERR_NODISK = 1,  /* ATA yok / LBA0 okunamadi */
  NOVA_VFS_ERR_NOFS = 2,    /* imza/BPB bozuk ya da destek disi */
  NOVA_VFS_ERR_NOTFOUND = 3,
  NOVA_VFS_ERR_ISDIR = 4,
  NOVA_VFS_ERR_TOOLARGE = 5,
  NOVA_VFS_ERR_BADCHAIN = 6,
  NOVA_VFS_ERR_IO = 7
};

typedef struct nova_vfs {
  struct fat_vol vol;
  uint32_t part_lba;
  uint8_t mounted;
} nova_vfs_t;

typedef struct nova_vfs_file {
  char name[13];       /* "AD.EXT", NUL sonlu */
  uint8_t attr;
  uint32_t cluster;
  uint32_t size;
} nova_vfs_file_t;

/* sec: cagiranin 512 baytlik sektor karalama alani (fat_parse_bpb icin sart). */
int nova_vfs_mount(nova_vfs_t *v, uint8_t sec[512]);
/* Kok dizin listesi: out[cap], nfound doldurulur. sec: 512B karalama. */
int nova_vfs_list(nova_vfs_t *v, uint8_t sec[512],
                  nova_vfs_file_t *out, int cap, int *nfound);
/* Tek dosya bilgisi (8.3, buyuk/kucuk duyarsiz). sec: 512B karalama. */
int nova_vfs_stat(nova_vfs_t *v, uint8_t sec[512],
                  const char *name, nova_vfs_file_t *out);
/* Dosya icerigi: fat_cache cagiranin (>= fat_secs*512B) alanidir.
   out_cap tavani asilirsa NOVA_VFS_ERR_TOOLARGE, zincir bozuksa BADCHAIN. */
int nova_vfs_read(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  const char *name,
                  uint8_t *out, uint32_t out_cap, uint32_t *out_len);
/* Akisli okuma: ayni kurallar, ancak icerik 512B parcalar halinde sink'e verilir.
   Buyuk tampon gerektirmez (kabuk cat dogrudan ekrana basar). Sink icinde
   VFS cagrisi YOK (yeniden-giris yasagi). out_len toplam bayt. */
typedef void (*nova_vfs_sink_fn)(const uint8_t *data, uint32_t len, void *ctx);
int nova_vfs_pump_chain(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  uint32_t start,
                  nova_vfs_sink_fn sink, void *ctx,
                  uint32_t cap, uint32_t *out_len);
int nova_vfs_pump(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  const nova_vfs_file_t *f,
                  nova_vfs_sink_fn sink, void *ctx, uint32_t *out_len);
int nova_vfs_read_stream(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  const char *name,
                  nova_vfs_sink_fn sink, void *ctx, uint32_t *out_len);
const char *nova_vfs_err_name(int code);
#endif
