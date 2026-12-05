// NovaOS NovaFS — gunluklu taslagin salt-okunur cegi (Faz 11, fail-closed)
// Katman: kernel/fs. Kullandiklari: ata.h. YASAK: ekrana yazma, panic,
//   global tampon (cagiran verir), yazma (gunluk + yazma v2.0).
// Yerlesim (kucuk-endian): superblok (1 sektor, taban LBA):
//   off0 "NVFS" + u16 ver(=1) + u16 dosya-sayisi(<=64); off32'den itibaren
//   her girdi 32B: ad[12] (NUL'lu) + u32 mutlak-LBA + u32 boyut(<=8KB) + u32 bayrak.
// Veri dogrudan mutlak LBA kosularinda durur (FAT zinciri YOK: basitlik).
// Girdi tablosu superblok SONRASI sektorlerde: i. girdi =
//   sektor (taban+1+i/16), ofset (i%16)*32. Superblok sektoru yalniz baslik.
// FAT ile yan yana yasar: ikinci volum olarak takilir (ayni diskte ayri LBA).
// FAT ile yan yana yasar: ikinci volum olarak takilir (ayni diskte ayri LBA).
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/DOSYA-SISTEMI.md Faz 11.
#ifndef NOVA_FS_NOVA_NOVAFS_H
#define NOVA_FS_NOVA_NOVAFS_H
#include <stdint.h>

#define NOVA_NOVAFS_MAX_FILE 8192u   /* tek dosya tavani (VFS ile ayni) */
#define NOVA_NOVAFS_MAX_DIRENT 64u   /* girdi tavani */
#define NOVA_NOVAFS_VER 1u

enum {
  NOVA_NOVAFS_OK = 0,
  NOVA_NOVAFS_ERR_NOFS = 1,     /* sihir/ver/adet disi */
  NOVA_NOVAFS_ERR_NOTFOUND = 2,
  NOVA_NOVAFS_ERR_TOOLARGE = 3,
  NOVA_NOVAFS_ERR_IO = 4
};

typedef struct nova_novafs {
  uint32_t base_lba;
  uint16_t count;
  uint8_t mounted;
} nova_novafs_t;

typedef struct nova_novafs_file {
  char name[13];       /* NUL sonlu */
  uint32_t lba;
  uint32_t size;
} nova_novafs_file_t;

/* sec: cagiranin 512B karalamasi. base: superblok LBA'si. */
int nova_novafs_mount(nova_novafs_t *v, uint8_t sec[512], uint32_t base);
int nova_novafs_list(nova_novafs_t *v, uint8_t sec[512],
                     nova_novafs_file_t *out, int cap, int *nfound);
int nova_novafs_stat(nova_novafs_t *v, uint8_t sec[512],
                     const char *name, nova_novafs_file_t *out);
int nova_novafs_read(nova_novafs_t *v, uint8_t sec[512],
                     const char *name,
                     uint8_t *out, uint32_t out_cap, uint32_t *out_len);
typedef void (*nova_novafs_sink_fn)(const uint8_t *data, uint32_t len, void *ctx);
int nova_novafs_read_stream(nova_novafs_t *v, uint8_t sec[512],
                     const char *name,
                     nova_novafs_sink_fn sink, void *ctx, uint32_t *out_len);
const char *nova_novafs_err_name(int code);
#endif
