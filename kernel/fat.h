// NovaOS Faz 6.1-6.2 — MBR + FAT12/16 salt-okunur (fail-closed, sinirli)
// Arastirma: OSDev FAT + Partition_Table + Microsoft FAT spec ozeti (117 kaynak).
// Kurallar: 55AA imzasi sart, BPB alanlari aralik denetimli, kume zinciri <=4096 adim,
// bozuk/sonsuz zincirde DUR (panic degil, hata kodu — shell "disk" gosterir).
#ifndef NOVA_FAT_H
#define NOVA_FAT_H
#include <stdint.h>
enum { FAT_OK=0, FAT_BAD_SIG=1, FAT_BAD_BPB=2, FAT_BAD_CHAIN=3, FAT_UNSUP=4 };
struct fat_vol {
  uint16_t bytes_per_sec;   // 512/1024/2048/4096
  uint8_t  sec_per_clus;    // 1,2,4,8,16,32,64,128
  uint16_t reserved;        // >=1
  uint8_t  fats;            // 1..2
  uint16_t root_entries;
  uint32_t total_secs;
  uint16_t fat_secs;        // FAT12/16 icin >0
  uint8_t  type;            // 12 veya 16 (32 Faz 6.5)
  uint32_t fat_start;       // LBA
  uint32_t root_start;      // LBA
  uint32_t data_start;      // LBA
  uint32_t clusters;        // veri kumesi sayisi
};
struct mbr_part { uint8_t boot; uint8_t type; uint32_t lba; uint32_t secs; };
struct fat_dirent { char name[13]; uint8_t attr; uint32_t size; uint32_t cluster; };
int mbr_check(const uint8_t sec[512]);                 // 0=OK (55AA var)
int mbr_parse(const uint8_t sec[512], struct mbr_part out[4]);
int fat_find_partition(const uint8_t mbr[512], uint32_t *out_lba, uint8_t *out_type);
int fat_parse_bpb(const uint8_t sec[512], uint32_t part_lba, struct fat_vol *v);
uint32_t fat_next(const uint8_t *fat, uint32_t cluster, uint8_t type); // 0xFFFFFFFF=hata
int fat_chain_len(const uint8_t *fat, uint32_t start, uint8_t type, uint32_t *out_len);
uint32_t fat_cluster_lba(const struct fat_vol *v, uint32_t cluster);
int fat_parse_dir_sector(const uint8_t sec[512], struct fat_dirent *out, int max, int *nfound);
int fat_match_83(const uint8_t raw[11], const char *input);
const char *fat_err_name(int c);
#endif
