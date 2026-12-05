/* NovaOS FAT12/16 salt-okunur: MBR + BPB + zincir takip (sinirli, guvenli).
   Neden salt-okunur? Yazma = ayirma + asınma + guc-kesintisi riski; once okuma
   kanitlanir (Faz 6), yazma Faz 6.5'e birakilir (OSDev "Creating a fresh FAT" notu). */
#include "fat.h"
static uint16_t rd16(const uint8_t *p){ return (uint16_t)(p[0]|(p[1]<<8)); }
static uint32_t rd32(const uint8_t *p){ return (uint32_t)(p[0]|(p[1]<<8)|(p[2]<<16)|(p[3]<<24)); }
const char *fat_err_name(int c){
  switch(c){ case FAT_OK: return "OK"; case FAT_BAD_SIG: return "IMZA";
    case FAT_BAD_BPB: return "BPB"; case FAT_BAD_CHAIN: return "ZINCIR";
    default: return "DESTEK-DISI"; }
}
int mbr_check(const uint8_t sec[512]){
  if(!sec) return FAT_BAD_SIG;
  if(sec[510]!=0x55 || sec[511]!=0xAA) return FAT_BAD_SIG;
  return FAT_OK;
}
static int pow2_ok(uint8_t v){ return v==1||v==2||v==4||v==8||v==16||v==32||v==64||v==128; }
int fat_parse_bpb(const uint8_t sec[512], uint32_t part_lba, struct fat_vol *v){
  if(!sec || !v) return FAT_BAD_BPB;
  if(sec[510]!=0x55 || sec[511]!=0xAA) return FAT_BAD_SIG;
  uint16_t bps = rd16(sec+11);
  uint8_t spc = sec[13];
  uint16_t rsv = rd16(sec+14);
  uint8_t nf = sec[16];
  uint16_t root = rd16(sec+17);
  uint16_t ts16 = rd16(sec+19);
  uint8_t media = sec[21];
  uint16_t fs16 = rd16(sec+22);
  uint32_t ts32 = rd32(sec+32);
  if(bps!=512 && bps!=1024 && bps!=2048 && bps!=4096) return FAT_BAD_BPB;
  if(!pow2_ok(spc)) return FAT_BAD_BPB;
  if(rsv==0 || nf==0 || nf>2) return FAT_BAD_BPB;
  if(fs16==0) return FAT_UNSUP;   /* FAT32 Faz 6.5 */
  if(media<0xF0) return FAT_BAD_BPB;
  uint32_t total = ts16 ? ts16 : ts32;
  if(total==0) return FAT_BAD_BPB;
  uint32_t root_secs = (uint32_t)((root*32u + bps-1u)/bps);
  uint32_t data_secs = (total > (uint32_t)(rsv + nf*fs16 + root_secs))
    ? total - (rsv + (uint32_t)nf*fs16 + root_secs) : 0;
  if(data_secs==0) return FAT_BAD_BPB;
  uint32_t clusters = data_secs / spc;
  if(clusters<4085) v->type=12; else if(clusters<65525) v->type=16; else return FAT_UNSUP;
  v->bytes_per_sec=bps; v->sec_per_clus=spc; v->reserved=rsv; v->fats=nf;
  v->root_entries=root; v->total_secs=total; v->fat_secs=fs16;
  v->clusters=clusters;
  v->fat_start=part_lba+rsv;
  v->root_start=v->fat_start+(uint32_t)nf*fs16;
  v->data_start=v->root_start+root_secs;
  return FAT_OK;
}
uint32_t fat_next(const uint8_t *fat, uint32_t cl, uint8_t type){
  if(!fat || cl<2) return 0xFFFFFFFFu;
  if(type==16){
    uint32_t o = cl*2u;
    uint32_t v = fat[o]|((uint32_t)fat[o+1]<<8);
    if(v>=0xFFF7u) return v;       /* son/bozuk ozel degerler ust katmana bildirilir */
    if(v<2 || v>=0xFFF0u) return 0xFFFFFFFFu;
    return v;
  }else if(type==12){
    uint32_t o = (cl*3u)/2u;
    uint32_t v;
    if(cl&1) v = (fat[o]>>4)|((uint32_t)fat[o+1]<<4);
    else v = fat[o]|((uint32_t)(fat[o+1]&0x0F)<<8);
    v &= 0xFFFu;
    if(v>=0xFF7u) return v;
    if(v<2) return 0xFFFFFFFFu;
    return v;
  }
  return 0xFFFFFFFFu;
}
int fat_chain_len(const uint8_t *fat, uint32_t start, uint8_t type, uint32_t *out){
  if(!fat || start<2) return FAT_BAD_CHAIN;
  uint32_t n=0, cl=start;
  for(int i=0;i<4096;i++){
    uint32_t nx = fat_next(fat, cl, type);
    if(nx==0xFFFFFFFFu) return FAT_BAD_CHAIN;
    n++;
    if((type==16 && nx>=0xFFF8u) || (type==12 && nx>=0xFF8u)) { if(out) *out=n; return FAT_OK; }
    if(nx>=0xFF7u) return FAT_BAD_CHAIN;   /* kotu kume */
    cl=nx;
  }
  return FAT_BAD_CHAIN;   /* 4096 adimda bitmedi: sonsuz/bozuk zincir */
}
int mbr_parse(const uint8_t sec[512], struct mbr_part out[4]){
  if(!sec || !out) return FAT_BAD_SIG;
  if(sec[510]!=0x55 || sec[511]!=0xAA) return FAT_BAD_SIG;
  for(int i=0;i<4;i++){
    const uint8_t *e = sec + 0x1BE + i*16;
    out[i].boot = e[0];
    out[i].type = e[4];
    out[i].lba = e[8]|((uint32_t)e[9]<<8)|((uint32_t)e[10]<<16)|((uint32_t)e[11]<<24);
    out[i].secs = e[12]|((uint32_t)e[13]<<8)|((uint32_t)e[14]<<16)|((uint32_t)e[15]<<24);
  }
  return FAT_OK;
}
static int is_fat_type(uint8_t t){ return t==0x01||t==0x04||t==0x06||t==0x0E; }
int fat_find_partition(const uint8_t mbr[512], uint32_t *out_lba, uint8_t *out_type){
  if(!mbr) return FAT_BAD_SIG;
  if(mbr[510]!=0x55 || mbr[511]!=0xAA) return FAT_BAD_SIG;
  struct mbr_part p[4];
  mbr_parse(mbr, p);
  for(int i=0;i<4;i++) if(is_fat_type(p[i].type) && p[i].secs){ if(out_lba) *out_lba=p[i].lba; if(out_type) *out_type=p[i].type; return FAT_OK; }
  /* superfloppy: bolum yok ama LBA0'da gecerli BPB olabilir (Faz 6.0 ham okuma) */
  if(out_lba) *out_lba=0; if(out_type) *out_type=0;
  return FAT_OK;
}
uint32_t fat_cluster_lba(const struct fat_vol *v, uint32_t cl){
  if(!v || cl<2) return 0xFFFFFFFFu;
  return v->data_start + (cl-2u)*v->sec_per_clus;
}
static char up(char c){ return (c>='a'&&c<='z')?(char)(c-32):c; }
int fat_match_83(const uint8_t raw[11], const char *input){
  if(!raw || !input) return 0;
  /* "NAME.EXT", "NAME", "." , ".." — buyuk/kucuk duyarsiz, 8.3 sinirli */
  char want[11]; for(int i=0;i<11;i++) want[i]=' ';
  int ni=0, ei=8;
  /* nokta ayir */
  int dot=-1; for(int i=0;input[i];i++) if(input[i]=='.'){ dot=i; break; }
  if(dot<0){
    for(int i=0;input[i]&&ni<8;i++) want[ni++]=up(input[i]);
  }else{
    for(int i=0;i<dot&&ni<8;i++) want[ni++]=up(input[i]);
    for(int i=dot+1;input[i]&&ei<11;i++) want[ei++]=up(input[i]);
  }
  for(int i=0;i<11;i++) if(up((char)raw[i])!=want[i]) return 0;
  return 1;
}
int fat_parse_dir_sector(const uint8_t sec[512], struct fat_dirent *out, int max, int *nfound){
  if(!sec || !out || max<=0) return FAT_BAD_BPB;
  int n=0;
  for(int e=0;e<16;e++){
    const uint8_t *d = sec+e*32;
    if(d[0]==0x00) break;          /* dizin sonu */
    if(d[0]==0xE5) continue;       /* silinmis */
    uint8_t attr=d[11];
    if(attr==0x0F) continue;       /* LFN — Faz 6'da yok sayilir */
    if(attr&0x08) continue;        /* birim etiketi listelenmez */
    if(n>=max) break;
    /* 8.3 -> "AD.EXT" (nokta yalnizca ext varsa) */
    char tmp[13]; int p=0;
    int namelen=8; while(namelen>0 && d[namelen-1]==' ') namelen--;
    int extlen=3; while(extlen>0 && d[8+extlen-1]==' ') extlen--;
    for(int i=0;i<namelen&&p<8;i++) tmp[p++]=d[i];
    if(extlen>0){ if(p<12) tmp[p++]='.'; for(int i=0;i<extlen&&p<12;i++) tmp[p++]=d[8+i]; }
    tmp[p]=0;
    for(int i=0;i<=p&&i<13;i++){ out[n].name[i]=tmp[i]; }
    out[n].attr=attr;
    out[n].size=d[28]|((uint32_t)d[29]<<8)|((uint32_t)d[30]<<16)|((uint32_t)d[31]<<24);
    out[n].cluster=(uint32_t)d[26]|((uint32_t)d[27]<<8);
    n++;
  }
  if(nfound) *nfound=n;
  return FAT_OK;
}
