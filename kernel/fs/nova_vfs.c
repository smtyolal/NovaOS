/* NovaOS VFS uygulamasi: fat.c + ata.c uzerinde ince, saf bagdastirici.
   Kural: bu dosya cikti uretmez ve sistemi durdurmaz; her ariza kod doner.
   Buyukluk disiplini: dongulerin hepsi sabit tavanli (kilit disiplini). */
#include "nova_vfs.h"
#include "../ata.h"

const char *nova_vfs_err_name(int code){
  switch(code){
    case NOVA_VFS_OK: return "OK";
    case NOVA_VFS_ERR_NODISK: return "DISK-YOK";
    case NOVA_VFS_ERR_NOFS: return "FS-YOK";
    case NOVA_VFS_ERR_NOTFOUND: return "BULUNAMADI";
    case NOVA_VFS_ERR_ISDIR: return "DIZIN";
    case NOVA_VFS_ERR_TOOLARGE: return "COK-BUYUK";
    case NOVA_VFS_ERR_BADCHAIN: return "ZINCIR";
    default: return "GIRIS-CIKIS";
  }
}

static void name_copy(char dst[13], const char *src){
  int i = 0;
  for(; i < 12 && src[i]; i++) dst[i] = src[i];
  dst[i] = 0;
}

int nova_vfs_mount(nova_vfs_t *v, uint8_t sec[512]){
  if(!v || !sec) return NOVA_VFS_ERR_NOFS;
  v->mounted = 0;
  if(ata_detect_primary() == 0) return NOVA_VFS_ERR_NODISK;
  if(ata_read_lba28(0, 1, (uint16_t*)sec) != ATA_OK) return NOVA_VFS_ERR_NODISK;
  if(mbr_check(sec) != FAT_OK) return NOVA_VFS_ERR_NOFS;
  {
    uint32_t plba = 0;
    uint8_t ptype = 0;
    if(fat_find_partition(sec, &plba, &ptype) != FAT_OK) return NOVA_VFS_ERR_NOFS;
    if(plba != 0){
      if(ata_read_lba28(plba, 1, (uint16_t*)sec) != ATA_OK) return NOVA_VFS_ERR_NODISK;
    }
    if(fat_parse_bpb(sec, plba, &v->vol) != FAT_OK) return NOVA_VFS_ERR_NOFS;
    if(v->vol.bytes_per_sec != 512) return NOVA_VFS_ERR_NOFS;
    if(v->vol.fat_secs == 0 || v->vol.fat_secs > NOVA_VFS_FAT_SECS_MAX)
      return NOVA_VFS_ERR_NOFS;
    v->part_lba = plba;
    v->mounted = 1;
  }
  return NOVA_VFS_OK;
}

int nova_vfs_list(nova_vfs_t *v, uint8_t sec[512],
                  nova_vfs_file_t *out, int cap, int *nfound){
  uint32_t root_secs, s;
  int toplam = 0;
  if(!v || !sec || !out || cap <= 0) return NOVA_VFS_ERR_IO;
  if(!v->mounted) return NOVA_VFS_ERR_NOFS;
  root_secs = (uint32_t)((v->vol.root_entries * 32u + 511u) / 512u);
  if(root_secs == 0 || root_secs > 64) return NOVA_VFS_ERR_NOFS;
  for(s = 0; s < root_secs && toplam < cap; s++){
    struct fat_dirent de[16];
    int n = 0, i;
    if(ata_read_lba28(v->vol.root_start + s, 1, (uint16_t*)sec) != ATA_OK)
      return NOVA_VFS_ERR_IO;
    if(fat_parse_dir_sector(sec, de, 16, &n) != FAT_OK) return NOVA_VFS_ERR_IO;
    for(i = 0; i < n && toplam < cap; i++, toplam++){
      name_copy(out[toplam].name, de[i].name);
      out[toplam].attr = de[i].attr;
      out[toplam].cluster = de[i].cluster;
      out[toplam].size = de[i].size;
    }
    if(sec[0] == 0x00 && s > 0) break;
    if(toplam >= (int)NOVA_VFS_MAX_DIRENT) break;
  }
  if(nfound) *nfound = toplam;
  return NOVA_VFS_OK;
}

int nova_vfs_stat(nova_vfs_t *v, uint8_t sec[512],
                  const char *name, nova_vfs_file_t *out){
  uint32_t root_secs, s;
  if(!v || !sec || !name || !out) return NOVA_VFS_ERR_IO;
  if(!v->mounted) return NOVA_VFS_ERR_NOFS;
  if(!*name) return NOVA_VFS_ERR_NOTFOUND;
  root_secs = (uint32_t)((v->vol.root_entries * 32u + 511u) / 512u);
  if(root_secs == 0 || root_secs > 64) return NOVA_VFS_ERR_NOFS;
  for(s = 0; s < root_secs; s++){
    int e;
    if(ata_read_lba28(v->vol.root_start + s, 1, (uint16_t*)sec) != ATA_OK)
      return NOVA_VFS_ERR_IO;
    for(e = 0; e < 16; e++){
      const uint8_t *d = sec + (uint32_t)e * 32u;
      uint8_t raw[11];
      int i;
      if(d[0] == 0x00) return NOVA_VFS_ERR_NOTFOUND;
      if(d[0] == 0xE5 || d[11] == 0x0F || (d[11] & 0x08)) continue;
      for(i = 0; i < 11; i++) raw[i] = d[i];
      if(fat_match_83(raw, name)){
        struct fat_dirent tmp[1];
        int nf = 0;
        /* Adi fat_parse_dir_sector ile ayni kuralla duz yaz (nokta yalnizca ext varsa). */
        uint8_t one[512];
        for(i = 0; i < 512; i++) one[i] = 0;
        for(i = 0; i < 32; i++) one[i] = d[i];
        if(fat_parse_dir_sector(one, tmp, 1, &nf) != FAT_OK || nf != 1)
          return NOVA_VFS_ERR_IO;
        name_copy(out->name, tmp[0].name);
        out->attr = tmp[0].attr;
        out->cluster = tmp[0].cluster;
        out->size = tmp[0].size;
        return NOVA_VFS_OK;
      }
    }
  }
  return NOVA_VFS_ERR_NOTFOUND;
}

/* Ortak zincir yuruyusu: denetimler + FAT yukleme + kumeden kumeye sink'e akis.
   Hem tamponlu (read) hem akisli (read_stream) okuma bu tek kaynagi kullanir.
   Ayrica yol cozucu (nova_path) ayni pompayi kullanir: zincir mantigi ikizlenmez. */
struct nova_vfs_buf {
  uint8_t *dst;
  uint32_t cap;
  uint32_t pos;
};
static void nova_vfs_buf_sink(const uint8_t *d, uint32_t n, void *c){
  struct nova_vfs_buf *o = (struct nova_vfs_buf*)c;
  uint32_t k;
  if(!o || !d) return;
  for(k = 0; k < n && o->pos < o->cap; k++) o->dst[o->pos++] = d[k];
}
/* Ham zincir pompasi: start kumesinden baslar, EOC gorene veya cap bayta
   ulasana kadar sink'e verir. Sektor butcesi 256 ile sinirli (bozuk dizin
   zinciri diski sonduru sonduru okuyamaz). Cikti: OK + *out_len = verilen. */
int nova_vfs_pump_chain(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  uint32_t start,
                  nova_vfs_sink_fn sink, void *ctx,
                  uint32_t cap, uint32_t *out_len){
  uint32_t i, cur, verilen = 0, sektor = 0;
  int adim;
  if(!v || !sec || !fat_cache || !sink) return NOVA_VFS_ERR_IO;
  if(!v->mounted) return NOVA_VFS_ERR_NOFS;
  if(start < 2) return NOVA_VFS_ERR_BADCHAIN;
  if(v->vol.fat_secs == 0 || v->vol.fat_secs > fat_cache_secs)
    return NOVA_VFS_ERR_TOOLARGE;
  for(i = 0; i < v->vol.fat_secs; i++){
    if(ata_read_lba28(v->vol.fat_start + i, 1, (uint16_t*)sec) != ATA_OK)
      return NOVA_VFS_ERR_IO;
    for(adim = 0; adim < 256; adim++){
      fat_cache[i * 512u + (uint32_t)adim * 2u] = sec[adim * 2u];
      fat_cache[i * 512u + (uint32_t)adim * 2u + 1u] = sec[adim * 2u + 1u];
    }
  }
  cur = start;
  adim = 0;
  while(verilen < cap && adim < (int)NOVA_VFS_MAX_CHAIN){
    uint32_t lba = fat_cluster_lba(&v->vol, cur);
    uint8_t s;
    if(lba == 0xFFFFFFFFu) return NOVA_VFS_ERR_BADCHAIN;
    for(s = 0; s < v->vol.sec_per_clus && verilen < cap; s++){
      uint32_t n;
      if(++sektor > 256) return NOVA_VFS_ERR_BADCHAIN;  /* dizin sektor tavani */
      if(ata_read_lba28(lba + s, 1, (uint16_t*)sec) != ATA_OK)
        return NOVA_VFS_ERR_IO;
      n = (cap - verilen > 512) ? 512 : (cap - verilen);
      sink(sec, n, ctx);
      verilen += n;
    }
    if(verilen >= cap) break;
    {
      uint32_t nx = fat_next(fat_cache, cur, v->vol.type);
      if(nx == 0xFFFFFFFFu) return NOVA_VFS_ERR_BADCHAIN;
      if((v->vol.type == 16 && nx >= 0xFFF8u) ||
         (v->vol.type == 12 && nx >= 0xFF8u)) break;
      if(nx >= 0xFF7u) return NOVA_VFS_ERR_BADCHAIN;
      cur = nx;
    }
    adim++;
  }
  if(out_len) *out_len = verilen;
  return NOVA_VFS_OK;
}
int nova_vfs_pump(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  const nova_vfs_file_t *f,
                  nova_vfs_sink_fn sink, void *ctx, uint32_t *out_len){
  uint32_t got = 0;
  int r;
  if(!f) return NOVA_VFS_ERR_IO;
  if(!v || !v->mounted) return NOVA_VFS_ERR_NOFS;
  if(f->size == 0){ if(out_len) *out_len = 0; return NOVA_VFS_OK; }
  if(f->cluster < 2) return NOVA_VFS_ERR_BADCHAIN;
  r = nova_vfs_pump_chain(v, sec, fat_cache, fat_cache_secs, f->cluster,
                          sink, ctx, f->size, &got);
  if(r != NOVA_VFS_OK) return r;
  if(got != f->size) return NOVA_VFS_ERR_BADCHAIN;  /* erken EOC: zincir kisa */
  if(out_len) *out_len = got;
  return NOVA_VFS_OK;
}

int nova_vfs_read(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  const char *name,
                  uint8_t *out, uint32_t out_cap, uint32_t *out_len){
  nova_vfs_file_t f;
  struct nova_vfs_buf o;
  int r;
  if(!v || !sec || !fat_cache || !name || !out) return NOVA_VFS_ERR_IO;
  if(!v->mounted) return NOVA_VFS_ERR_NOFS;
  r = nova_vfs_stat(v, sec, name, &f);
  if(r != NOVA_VFS_OK) return r;
  if(f.attr & 0x10) return NOVA_VFS_ERR_ISDIR;
  if(f.size > NOVA_VFS_MAX_FILE) return NOVA_VFS_ERR_TOOLARGE;
  if(f.size > out_cap) return NOVA_VFS_ERR_TOOLARGE;
  o.dst = out; o.cap = out_cap; o.pos = 0;
  return nova_vfs_pump(v, sec, fat_cache, fat_cache_secs, &f,
                       nova_vfs_buf_sink, &o, out_len);
}

int nova_vfs_read_stream(nova_vfs_t *v, uint8_t sec[512],
                  uint8_t *fat_cache, uint32_t fat_cache_secs,
                  const char *name,
                  nova_vfs_sink_fn sink, void *ctx, uint32_t *out_len){
  nova_vfs_file_t f;
  int r;
  if(!v || !sec || !fat_cache || !name || !sink) return NOVA_VFS_ERR_IO;
  if(!v->mounted) return NOVA_VFS_ERR_NOFS;
  r = nova_vfs_stat(v, sec, name, &f);
  if(r != NOVA_VFS_OK) return r;
  if(f.attr & 0x10) return NOVA_VFS_ERR_ISDIR;
  if(f.size > NOVA_VFS_MAX_FILE) return NOVA_VFS_ERR_TOOLARGE;
  return nova_vfs_pump(v, sec, fat_cache, fat_cache_secs, &f,
                       sink, ctx, out_len);
}
