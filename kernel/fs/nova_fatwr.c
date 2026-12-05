/* NovaOS FAT yazma uygulamasi: ayirma + veri + FAT + dizin (bu sirada).
   Tum donguler tavanli; her ariza kod doner, panic YOK. FAT12 destegi
   nibble duzeyinde okuma-yazma ile (cift kume alt 12 bit, tek kume ust 12). */
#include "nova_fatwr.h"
#include "../ata.h"

const char *nova_fatwr_err_name(int code){
  switch(code){
    case NOVA_FATWR_OK: return "OK";
    case NOVA_FATWR_ERR_NOFS: return "FS-YOK";
    case NOVA_FATWR_ERR_BADNAME: return "AD-HATASI";
    case NOVA_FATWR_ERR_TOOLARGE: return "COK-BUYUK";
    case NOVA_FATWR_ERR_EXISTS: return "VAR";
    case NOVA_FATWR_ERR_NOSPACE: return "YER-YOK";
    default: return "GIRIS-CIKIS";
  }
}

/* 8.3 ham ad kur (fat_match_83 ile ayni esleme). 0=kuruldu, -1=bozuk ad. */
static int name_raw(const char *in, uint8_t raw[11]){
  int ni = 0, ei = 8, i = 0, dot = -1;
  if(!in || !raw) return -1;
  for(i = 0; in[i]; i++){ if(in[i] == '.'){ dot = i; break; } }
  for(i = 0; i < 11; i++) raw[i] = ' ';
  if(dot < 0){
    for(i = 0; in[i] && ni < 8; i++, ni++){
      char c = in[i];
      if(c < 33 || c > 126 || c == '/' || c == '\\') return -1;
      raw[ni] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    if(in[i]) return -1;  /* 8 harften uzun */
    if(ni == 0) return -1;
  }else{
    for(i = 0; i < dot && ni < 8; i++, ni++){
      char c = in[i];
      if(c < 33 || c > 126 || c == '/' || c == '\\') return -1;
      raw[ni] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    if(i < dot) return -1;
    if(ni == 0) return -1;
    for(i = dot + 1; in[i] && ei < 11; i++, ei++){
      char c = in[i];
      if(c < 33 || c > 126 || c == '/' || c == '\\' || c == '.') return -1;
      raw[ei] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    }
    if(in[i]) return -1;  /* ext 3'ten uzun */
  }
  return 0;
}

/* Ham FAT girdisi (0 = bos kume dahil okunur; fat_next bosu hata sayar). */
static uint32_t fat_raw(const uint8_t *fat, uint32_t cl, uint8_t type){
  uint32_t o, v;
  if(type == 16){
    o = cl * 2u;
    return (uint32_t)fat[o] | ((uint32_t)fat[o + 1] << 8);
  }
  o = (cl * 3u) / 2u;
  if(cl & 1) v = ((uint32_t)fat[o] >> 4) | ((uint32_t)fat[o + 1] << 4);
  else v = (uint32_t)fat[o] | (((uint32_t)fat[o + 1] & 0x0Fu) << 8);
  return v & 0xFFFu;
}

static void fat_set(uint8_t *fat, uint32_t cl, uint32_t val, uint8_t type){
  uint32_t o;
  if(type == 16){
    o = cl * 2u;
    fat[o] = (uint8_t)(val & 0xFFu);
    fat[o + 1] = (uint8_t)((val >> 8) & 0xFFu);
    return;
  }
  o = (cl * 3u) / 2u;
  val &= 0xFFFu;
  if(cl & 1){
    fat[o] = (uint8_t)((fat[o] & 0x0Fu) | ((val & 0x0Fu) << 4));
    fat[o + 1] = (uint8_t)((val >> 4) & 0xFFu);
  }else{
    fat[o] = (uint8_t)(val & 0xFFu);
    fat[o + 1] = (uint8_t)((fat[o + 1] & 0xF0u) | ((val >> 8) & 0x0Fu));
  }
}

int nova_fatwr_write(nova_vfs_t *v, uint8_t sec[512],
                     uint8_t *fat_cache, uint32_t fat_cache_secs,
                     const char *name,
                     const uint8_t *data, uint32_t len){
  uint8_t raw[11];
  uint32_t bpc, nclus, i, cl, root_secs, s;
  uint32_t start = 0, prev = 0, got = 0;
  if(!v || !sec || !fat_cache || !name) return NOVA_FATWR_ERR_IO;
  if(!v->mounted) return NOVA_FATWR_ERR_NOFS;
  if(len > NOVA_FATWR_MAX_FILE) return NOVA_FATWR_ERR_TOOLARGE;
  if(name_raw(name, raw) != 0) return NOVA_FATWR_ERR_BADNAME;
  if(v->vol.fat_secs == 0 || v->vol.fat_secs > fat_cache_secs)
    return NOVA_FATWR_ERR_TOOLARGE;
  bpc = (uint32_t)v->vol.sec_per_clus * 512u;
  nclus = (len + bpc - 1u) / bpc;  /* len=0 -> 0 kume (bos dosya) */

  /* 1) FAT'i onbellegi yukle (okuma disipliniyle ayni). */
  for(i = 0; i < v->vol.fat_secs; i++){
    if(ata_read_lba28(v->vol.fat_start + i, 1, (uint16_t*)sec) != ATA_OK)
      return NOVA_FATWR_ERR_IO;
    for(uint32_t k = 0; k < 256; k++){
      fat_cache[i * 512u + k * 2u] = sec[k * 2u];
      fat_cache[i * 512u + k * 2u + 1u] = sec[k * 2u + 1u];
    }
  }
  /* 2) Ad cakismasi + bos dizin yuvasi tara (kok dizin, salt-okunur okuma). */
  root_secs = (uint32_t)((v->vol.root_entries * 32u + 511u) / 512u);
  if(root_secs == 0 || root_secs > 64) return NOVA_FATWR_ERR_NOFS;
  {
    int free_s = -1, free_e = -1, bitti = 0;
    for(s = 0; s < root_secs && !bitti; s++){
      if(ata_read_lba28(v->vol.root_start + s, 1, (uint16_t*)sec) != ATA_OK)
        return NOVA_FATWR_ERR_IO;
      for(int e = 0; e < 16; e++){
        const uint8_t *d = sec + (uint32_t)e * 32u;
        if(d[0] == 0x00){ if(free_s < 0){ free_s = (int)s; free_e = e; } bitti = 1; break; }
        if(d[0] == 0xE5){ if(free_s < 0){ free_s = (int)s; free_e = e; } continue; }
        if(d[11] == 0x0F || (d[11] & 0x08)) continue;
        {
          int eq = 1;
          for(int k = 0; k < 11; k++){
            char a = (char)d[k], b = (char)raw[k];
            if(a >= 'a' && a <= 'z') a -= 32;
            if(a != b){ eq = 0; break; }
          }
          if(eq) return NOVA_FATWR_ERR_EXISTS;
        }
      }
    }
    if(free_s < 0) return NOVA_FATWR_ERR_NOSPACE;
    /* 3) Bos kumeleri ayir (bellekte zincirle, diske henuz dokunma). */
    if(nclus > 0){
      uint32_t limit = v->vol.clusters + 2u;
      for(cl = 2; cl < limit && got < nclus; cl++){
        if(fat_raw(fat_cache, cl, v->vol.type) == 0){
          if(start == 0) start = cl;
          else fat_set(fat_cache, prev, cl, v->vol.type);
          prev = cl;
          got++;
        }
        if(cl > 70000u) break;  /* tarama tavani (FAT16 siniri) */
      }
      if(got < nclus) return NOVA_FATWR_ERR_NOSPACE;
      fat_set(fat_cache, prev,
              (v->vol.type == 16) ? 0xFFFFu : 0xFFFu, v->vol.type);
    }
    /* 4) ONCE veri: kume sektorlerini yaz. */
    if(nclus > 0){
      uint32_t off = 0, cur = start;
      while(off < len){
        uint32_t lba = fat_cluster_lba(&v->vol, cur);
        uint8_t k;
        if(lba == 0xFFFFFFFFu) return NOVA_FATWR_ERR_IO;
        for(k = 0; k < v->vol.sec_per_clus && off < len; k++){
          uint32_t n = (len - off > 512) ? 512 : (len - off);
          for(uint32_t z = 0; z < 512; z++) sec[z] = 0;
          for(uint32_t z = 0; z < n; z++) sec[z] = data[off + z];
          if(ata_write_lba28(lba + k, 1, (uint16_t*)sec) != ATA_OK)
            return NOVA_FATWR_ERR_IO;
          off += n;
        }
        if(off >= len) break;
        {
          uint32_t nx = fat_raw(fat_cache, cur, v->vol.type);
          if(nx < 2) return NOVA_FATWR_ERR_IO;
          cur = nx;
        }
      }
    }
    /* 5) SONRA FAT: tum kopyalari geri yaz. */
    for(uint8_t f = 0; f < v->vol.fats; f++){
      for(i = 0; i < v->vol.fat_secs; i++){
        for(uint32_t k = 0; k < 256; k++){
          sec[k * 2u] = fat_cache[i * 512u + k * 2u];
          sec[k * 2u + 1u] = fat_cache[i * 512u + k * 2u + 1u];
        }
        if(ata_write_lba28(v->vol.fat_start + (uint32_t)f * v->vol.fat_secs + i,
                           1, (uint16_t*)sec) != ATA_OK)
          return NOVA_FATWR_ERR_IO;
      }
    }
    /* 6) EN SON dizin: tek sektoru oku, girdiyi yaz, geri yaz. */
    {
      uint8_t *d;
      if(ata_read_lba28(v->vol.root_start + (uint32_t)free_s, 1,
                        (uint16_t*)sec) != ATA_OK)
        return NOVA_FATWR_ERR_IO;
      d = sec + (uint32_t)free_e * 32u;
      for(int k = 0; k < 32; k++) d[k] = 0;
      for(int k = 0; k < 11; k++) d[k] = raw[k];
      d[11] = 0x20;  /* arsiv */
      d[26] = (uint8_t)(start & 0xFFu);
      d[27] = (uint8_t)((start >> 8) & 0xFFu);
      d[28] = (uint8_t)(len & 0xFFu);
      d[29] = (uint8_t)((len >> 8) & 0xFFu);
      d[30] = (uint8_t)((len >> 16) & 0xFFu);
      d[31] = (uint8_t)((len >> 24) & 0xFFu);
      if(ata_write_lba28(v->vol.root_start + (uint32_t)free_s, 1,
                         (uint16_t*)sec) != ATA_OK)
        return NOVA_FATWR_ERR_IO;
    }
  }
  return NOVA_FATWR_OK;
}
