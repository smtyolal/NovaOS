/* NovaOS NovaFS uygulamasi: superblok + girdi tablosu + dogrudan LBA okuma.
   Sihir sozcugu: "NVFS" (superblok ilk 4 bayt). Tum okumalar cagiranin
   sec karalamasiyla; sonuc kod doner, panic YOK. */
#include "nova_novafs.h"
#include "../ata.h"

const char *nova_novafs_err_name(int code){
  switch(code){
    case NOVA_NOVAFS_OK: return "OK";
    case NOVA_NOVAFS_ERR_NOFS: return "FS-YOK";
    case NOVA_NOVAFS_ERR_NOTFOUND: return "BULUNAMADI";
    case NOVA_NOVAFS_ERR_TOOLARGE: return "COK-BUYUK";
    default: return "GIRIS-CIKIS";
  }
}

static uint16_t rd16(const uint8_t *p){ return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p){
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int up(int c){ return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static int eq_ci(const char *a, const char *b){
  int i;
  for(i = 0; i < 13; i++){
    if(up(a[i]) != up(b[i])) return 0;
    if(!a[i]) return 1;
  }
  return 1;
}

int nova_novafs_mount(nova_novafs_t *v, uint8_t sec[512], uint32_t base){
  uint16_t ver, cnt;
  if(!v || !sec) return NOVA_NOVAFS_ERR_IO;
  v->mounted = 0;
  if(ata_read_lba28(base, 1, (uint16_t*)sec) != ATA_OK)
    return NOVA_NOVAFS_ERR_IO;
  if(!(sec[0] == 'N' && sec[1] == 'V' && sec[2] == 'F' && sec[3] == 'S'))
    return NOVA_NOVAFS_ERR_NOFS;
  ver = rd16(sec + 4);
  cnt = rd16(sec + 6);
  if(ver != NOVA_NOVAFS_VER) return NOVA_NOVAFS_ERR_NOFS;
  if(cnt > NOVA_NOVAFS_MAX_DIRENT) return NOVA_NOVAFS_ERR_NOFS;
  v->base_lba = base;
  v->count = cnt;
  v->mounted = 1;
  return NOVA_NOVAFS_OK;
}

/* Girdi oku: i. girdi = sektor (taban+1+i/16), ofset (i%16)*32. */
static int entry_at(nova_novafs_t *v, uint8_t sec[512], uint16_t i,
                    nova_novafs_file_t *out){
  uint32_t secno, seoff;
  int k;
  if(i >= v->count) return NOVA_NOVAFS_ERR_NOTFOUND;
  secno = 1u + (uint32_t)i / 16u;
  seoff = ((uint32_t)i % 16u) * 32u;
  if(ata_read_lba28(v->base_lba + secno, 1, (uint16_t*)sec) != ATA_OK)
    return NOVA_NOVAFS_ERR_IO;
  if(!sec[seoff]) return NOVA_NOVAFS_ERR_NOTFOUND;  /* bos yuva */
  for(k = 0; k < 12; k++) out->name[k] = (char)sec[seoff + (uint32_t)k];
  out->name[12] = 0;
  out->lba = rd32(sec + seoff + 12);
  out->size = rd32(sec + seoff + 16);
  if(out->size > NOVA_NOVAFS_MAX_FILE) return NOVA_NOVAFS_ERR_TOOLARGE;
  return NOVA_NOVAFS_OK;
}

int nova_novafs_list(nova_novafs_t *v, uint8_t sec[512],
                     nova_novafs_file_t *out, int cap, int *nfound){
  int toplam = 0;
  uint16_t i;
  if(!v || !sec || !out || cap <= 0) return NOVA_NOVAFS_ERR_IO;
  if(!v->mounted) return NOVA_NOVAFS_ERR_NOFS;
  for(i = 0; i < v->count && toplam < cap; i++){
    nova_novafs_file_t f;
    int r = entry_at(v, sec, i, &f);
    if(r == NOVA_NOVAFS_ERR_NOTFOUND) continue;  /* bos yuva atlanir */
    if(r != NOVA_NOVAFS_OK) return r;
    out[toplam++] = f;
    if(toplam >= (int)NOVA_NOVAFS_MAX_DIRENT) break;
  }
  if(nfound) *nfound = toplam;
  return NOVA_NOVAFS_OK;
}

int nova_novafs_stat(nova_novafs_t *v, uint8_t sec[512],
                     const char *name, nova_novafs_file_t *out){
  uint16_t i;
  if(!v || !sec || !name || !out) return NOVA_NOVAFS_ERR_IO;
  if(!v->mounted) return NOVA_NOVAFS_ERR_NOFS;
  if(!*name) return NOVA_NOVAFS_ERR_NOTFOUND;
  for(i = 0; i < v->count; i++){
    nova_novafs_file_t f;
    int r = entry_at(v, sec, i, &f);
    if(r == NOVA_NOVAFS_ERR_NOTFOUND) continue;
    if(r != NOVA_NOVAFS_OK) return r;
    if(eq_ci(f.name, name)){ *out = f; return NOVA_NOVAFS_OK; }
  }
  return NOVA_NOVAFS_ERR_NOTFOUND;
}

int nova_novafs_read_stream(nova_novafs_t *v, uint8_t sec[512],
                     const char *name,
                     nova_novafs_sink_fn sink, void *ctx, uint32_t *out_len){
  nova_novafs_file_t f;
  uint32_t kalan, lba;
  int r;
  if(!v || !sec || !name || !sink) return NOVA_NOVAFS_ERR_IO;
  if(!v->mounted) return NOVA_NOVAFS_ERR_NOFS;
  r = nova_novafs_stat(v, sec, name, &f);
  if(r != NOVA_NOVAFS_OK) return r;
  if(f.size == 0){ if(out_len) *out_len = 0; return NOVA_NOVAFS_OK; }
  kalan = f.size;
  lba = f.lba;
  while(kalan > 0){
    uint32_t n = kalan > 512 ? 512 : kalan;
    if(ata_read_lba28(lba, 1, (uint16_t*)sec) != ATA_OK)
      return NOVA_NOVAFS_ERR_IO;
    sink(sec, n, ctx);
    kalan -= n;
    lba++;
    if(lba == 0) return NOVA_NOVAFS_ERR_IO;  /* tasma */
  }
  if(out_len) *out_len = f.size;
  return NOVA_NOVAFS_OK;
}

struct nova_novafs_buf { uint8_t *dst; uint32_t cap; uint32_t pos; };
static void novafs_sink(const uint8_t *d, uint32_t n, void *c){
  struct nova_novafs_buf *o = (struct nova_novafs_buf*)c;
  uint32_t k;
  if(!o || !d) return;
  for(k = 0; k < n && o->pos < o->cap; k++) o->dst[o->pos++] = d[k];
}

int nova_novafs_read(nova_novafs_t *v, uint8_t sec[512],
                     const char *name,
                     uint8_t *out, uint32_t out_cap, uint32_t *out_len){
  nova_novafs_file_t f;
  struct nova_novafs_buf o;
  int r;
  if(!out) return NOVA_NOVAFS_ERR_IO;
  r = nova_novafs_stat(v, sec, name, &f);
  if(r != NOVA_NOVAFS_OK) return r;
  if(f.size > NOVA_NOVAFS_MAX_FILE) return NOVA_NOVAFS_ERR_TOOLARGE;
  if(f.size > out_cap) return NOVA_NOVAFS_ERR_TOOLARGE;
  o.dst = out; o.cap = out_cap; o.pos = 0;
  return nova_novafs_read_stream(v, sec, name, novafs_sink, &o, out_len);
}
