/* NovaOS yol cozucu uygulamasi: ayristir (kacis denetimli) + yurume.
   Dizin okuma: kok = root sektorleri; alt dizin = pump_chain ile zincir
   icerigi cagiranin dizin tamponuna toplanir, sonra taranir. Tum donguler
   tavanli; ariza = kod, panic YOK. */
#include "nova_path.h"
#include "../ata.h"

const char *nova_path_err_name(int code){
  if(code == NOVA_PATH_ERR_ESCAPE) return "KACIS";
  if(code == NOVA_PATH_ERR_NOTDIR) return "DIZIN-DEGIL";
  return nova_vfs_err_name(code);
}

static int up(int c){ return (c >= 'a' && c <= 'z') ? c - 32 : c; }

/* Buyuk/kucuk duyarsiz esitlik (guvenli adlar, NUL sinirli, 13 tavanli). */
static int eq_ci(const char *a, const char *b){
  int i;
  for(i = 0; i < 13; i++){
    if(up(a[i]) != up(b[i])) return 0;
    if(!a[i]) return 1;
  }
  return 1;
}

/* Yol ayristirma: comps'e en cok 8 bilesen (her biri 12+NUL). Donus: adet.
   Negatif: -1 kotu girdi, -2 kokten kacis, -3 cok derin/uzun. */
static int path_split(const char *p, char comps[NOVA_PATH_DEPTH_MAX][13]){
  int n = 0, k;
  if(!p) return -1;
  while(*p == '/') p++;
  if(!*p) return 0;  /* kok */
  while(*p){
    if(n >= NOVA_PATH_DEPTH_MAX) return -3;
    k = 0;
    while(*p && *p != '/'){
      if(k >= NOVA_PATH_COMP_MAX) return -3;
      if((unsigned char)*p < 33) return -1;
      comps[n][k++] = *p++;
    }
    comps[n][k] = 0;
    if(k == 0) return -1;
    if(comps[n][0] == '.' && comps[n][1] == 0){
      /* "." : kal, bilesen sayma */
    }else if(comps[n][0] == '.' && comps[n][1] == '.' && comps[n][2] == 0){
      if(n == 0) return -2;  /* kokten yukari: kacis */
      n--;  /* bir onceki bileseni dusur */
    }else{
      n++;
    }
    while(*p == '/') p++;
  }
  return n;
}

/* Dizin toplayici: pump_chain sink'i, cagiranin tamponuna biriktirir. */
struct nova_path_buf {
  uint8_t *dst;
  uint32_t cap;
  uint32_t pos;
};
static void path_sink(const uint8_t *d, uint32_t n, void *c){
  struct nova_path_buf *o = (struct nova_path_buf*)c;
  uint32_t k;
  if(!o || !d) return;
  for(k = 0; k < n && o->pos < o->cap; k++) o->dst[o->pos++] = d[k];
}

/* Dizin icerigini tara: kok (clus=0) veya zincir. Eslesen ilk girdiyi
   pretty ad + attr/cluster/size ile dondurur. */
static int dir_find(nova_vfs_t *v, uint8_t sec[512],
                    uint8_t *fat_cache, uint32_t fat_cache_secs,
                    uint32_t clus, const char *want, nova_vfs_file_t *out){
  if(clus == 0){
    /* kok dizin: sektor sektor tara */
    uint32_t root_secs = (uint32_t)((v->vol.root_entries * 32u + 511u) / 512u);
    uint32_t s;
    if(root_secs == 0 || root_secs > 64) return NOVA_VFS_ERR_NOFS;
    for(s = 0; s < root_secs; s++){
      struct fat_dirent de[16];
      int n = 0, i;
      if(ata_read_lba28(v->vol.root_start + s, 1, (uint16_t*)sec) != ATA_OK)
        return NOVA_VFS_ERR_IO;
      if(fat_parse_dir_sector(sec, de, 16, &n) != FAT_OK)
        return NOVA_VFS_ERR_IO;
      for(i = 0; i < n; i++){
        if(eq_ci(de[i].name, want)){
          int k;
          for(k = 0; k < 13; k++) out->name[k] = de[i].name[k];
          out->attr = de[i].attr;
          out->cluster = de[i].cluster;
          out->size = de[i].size;
          return NOVA_VFS_OK;
        }
      }
      if(sec[0] == 0x00) break;
    }
    return NOVA_VFS_ERR_NOTFOUND;
  }
  /* alt dizin: zinciri topla (en cok 32KB), sonra dogrusal tara */
  {
    static uint8_t dirb[32768];
    struct nova_path_buf o;
    uint32_t got = 0, off;
    int r;
    o.dst = dirb; o.cap = sizeof(dirb); o.pos = 0;
    r = nova_vfs_pump_chain(v, sec, fat_cache, fat_cache_secs, clus,
                            path_sink, &o, sizeof(dirb), &got);
    if(r != NOVA_VFS_OK) return r;
    for(off = 0; off + 32 <= got; off += 32){
      const uint8_t *d = dirb + off;
      char tmp[13];
      int p = 0, nl = 8, el = 3, t, k2;
      if(d[0] == 0x00) break;  /* dizin sonu */
      if(d[0] == 0xE5 || d[11] == 0x0F || (d[11] & 0x08)) continue;
      /* pretty ad (fat_parse_dir_sector kurali: nokta yalnizca ext varsa) */
      while(nl > 0 && d[nl - 1] == ' ') nl--;
      while(el > 0 && d[8 + el - 1] == ' ') el--;
      for(t = 0; t < nl && p < 8; t++) tmp[p++] = (char)d[t];
      if(el > 0){ if(p < 12) tmp[p++] = '.'; for(t = 0; t < el && p < 12; t++) tmp[p++] = (char)d[8 + t]; }
      tmp[p] = 0;
      if(eq_ci(tmp, want)){
        for(k2 = 0; k2 <= p && k2 < 13; k2++) out->name[k2] = tmp[k2];
        out->attr = d[11];
        out->cluster = (uint32_t)d[26] | ((uint32_t)d[27] << 8);
        out->size = (uint32_t)d[28] | ((uint32_t)d[29] << 8) |
                    ((uint32_t)d[30] << 16) | ((uint32_t)d[31] << 24);
        return NOVA_VFS_OK;
      }
      if(off > 32700u) break;
    }
    return NOVA_VFS_ERR_NOTFOUND;
  }
}

int nova_path_open(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path, nova_vfs_file_t *out){
  char comps[NOVA_PATH_DEPTH_MAX][13];
  int n, i;
  uint32_t clus = 0;
  nova_vfs_file_t cur;
  if(!v || !sec || !fat_cache || !path || !out) return NOVA_VFS_ERR_IO;
  if(!v->mounted) return NOVA_VFS_ERR_NOFS;
  n = path_split(path, comps);
  if(n < 0){
    if(n == -2) return NOVA_PATH_ERR_ESCAPE;
    return NOVA_VFS_ERR_IO;
  }
  if(n == 0){
    for(i = 0; i < 13; i++) out->name[i] = 0;
    out->name[0] = '/';
    out->attr = 0x10;
    out->cluster = 0;
    out->size = 0;
    return NOVA_VFS_OK;
  }
  for(i = 0; i < n; i++){
    int r = dir_find(v, sec, fat_cache, fat_cache_secs, clus, comps[i], &cur);
    if(r != NOVA_VFS_OK) return r;
    if(i < n - 1){
      if(!(cur.attr & 0x10)) return NOVA_VFS_ERR_NOTFOUND;  /* ara dosya: yol yok */
      if(cur.cluster < 2) return NOVA_VFS_ERR_BADCHAIN;
      clus = cur.cluster;
    }else{
      *out = cur;
    }
  }
  return NOVA_VFS_OK;
}

int nova_path_list(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path,
                   nova_vfs_file_t *out, int cap, int *nfound){
  nova_vfs_file_t d;
  int r, toplam = 0;
  if(!v || !sec || !fat_cache || !path || !out || cap <= 0)
    return NOVA_VFS_ERR_IO;
  r = nova_path_open(v, sec, fat_cache, fat_cache_secs, path, &d);
  if(r != NOVA_VFS_OK) return r;
  if(!(d.attr & 0x10)) return NOVA_PATH_ERR_NOTDIR;
  if(d.cluster == 0)
    return nova_vfs_list(v, sec, out, cap, nfound);
  {
    static uint8_t dirb[32768];
    struct nova_path_buf o;
    uint32_t got = 0, off;
    o.dst = dirb; o.cap = sizeof(dirb); o.pos = 0;
    r = nova_vfs_pump_chain(v, sec, fat_cache, fat_cache_secs, d.cluster,
                            path_sink, &o, sizeof(dirb), &got);
    if(r != NOVA_VFS_OK) return r;
    for(off = 0; off + 32 <= got && toplam < cap; off += 32){
      const uint8_t *e = dirb + off;
      char tmp[13];
      int p = 0, nl = 8, el = 3, t;
      if(e[0] == 0x00) break;
      if(e[0] == 0xE5 || e[11] == 0x0F || (e[11] & 0x08)) continue;
      while(nl > 0 && e[nl - 1] == ' ') nl--;
      while(el > 0 && e[8 + el - 1] == ' ') el--;
      for(t = 0; t < nl && p < 8; t++) tmp[p++] = (char)e[t];
      if(el > 0){ if(p < 12) tmp[p++] = '.'; for(t = 0; t < el && p < 12; t++) tmp[p++] = (char)e[8 + t]; }
      tmp[p] = 0;
      if(tmp[0] == '.' && (tmp[1] == 0 || (tmp[1] == '.' && tmp[2] == 0))) continue;
      {
        int k;
        for(k = 0; k <= p && k < 13; k++) out[toplam].name[k] = tmp[k];
      }
      out[toplam].attr = e[11];
      out[toplam].cluster = (uint32_t)e[26] | ((uint32_t)e[27] << 8);
      out[toplam].size = (uint32_t)e[28] | ((uint32_t)e[29] << 8) |
                         ((uint32_t)e[30] << 16) | ((uint32_t)e[31] << 24);
      toplam++;
      if(toplam >= (int)NOVA_VFS_MAX_DIRENT) break;
      if(off > 32700u) break;
    }
  }
  if(nfound) *nfound = toplam;
  return NOVA_VFS_OK;
}

int nova_path_read_stream(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path,
                   nova_vfs_sink_fn sink, void *ctx, uint32_t *out_len){
  nova_vfs_file_t f;
  int r;
  if(!sink) return NOVA_VFS_ERR_IO;
  r = nova_path_open(v, sec, fat_cache, fat_cache_secs, path, &f);
  if(r != NOVA_VFS_OK) return r;
  if(f.attr & 0x10) return NOVA_VFS_ERR_ISDIR;
  if(f.size == 0){ if(out_len) *out_len = 0; return NOVA_VFS_OK; }
  if(f.size > NOVA_VFS_MAX_FILE) return NOVA_VFS_ERR_TOOLARGE;
  return nova_vfs_pump(v, sec, fat_cache, fat_cache_secs, &f, sink, ctx, out_len);
}

int nova_path_read(nova_vfs_t *v, uint8_t sec[512],
                   uint8_t *fat_cache, uint32_t fat_cache_secs,
                   const char *path,
                   uint8_t *out, uint32_t out_cap, uint32_t *out_len){
  nova_vfs_file_t f;
  struct nova_path_buf o;
  int r;
  if(!out) return NOVA_VFS_ERR_IO;
  r = nova_path_open(v, sec, fat_cache, fat_cache_secs, path, &f);
  if(r != NOVA_VFS_OK) return r;
  if(f.attr & 0x10) return NOVA_VFS_ERR_ISDIR;
  if(f.size > NOVA_VFS_MAX_FILE) return NOVA_VFS_ERR_TOOLARGE;
  if(f.size > out_cap) return NOVA_VFS_ERR_TOOLARGE;
  o.dst = out; o.cap = out_cap; o.pos = 0;
  return nova_vfs_pump(v, sec, fat_cache, fat_cache_secs, &f,
                       path_sink, &o, out_len);
}
