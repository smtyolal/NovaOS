/* NovaOS Faz 6.0 — ATA PIO polling (birincil kanal 0x1F0/0x3F6).
   Neden polling? Boot'ta IRQ henuz kararli degil; OSDev "Polling the Status vs IRQs"
   bolumu polling'i boot icin onerir. IRQ Faz 8'de (AHCI/PCI ile).
   Guvenlik: her bekleme pit timeout'lu; hata/zmn-asimi disinda sessiz devam YOK. */
#include "ata.h"
#include "io.h"
#define D_DATA 0x1F0
#define D_ERR  0x1F1
#define D_SEC  0x1F2
#define D_LBA0 0x1F3
#define D_LBA1 0x1F4
#define D_LBA2 0x1F5
#define D_DRV  0x1F6
#define D_ST   0x1F7
#define D_CMD  0x1F7
#define C_ALT  0x3F6
#define C_CTL  0x3F6
#define ST_BSY 0x80
#define ST_DRDY 0x40
#define ST_DF 0x20
#define ST_DRQ 0x08
#define ST_ERR 0x01
extern uint32_t pit_get_ticks(void);
static void delay400(void){
  (void)inb(C_ALT); (void)inb(C_ALT); (void)inb(C_ALT); (void)inb(C_ALT);
}
static int wait_bsy0(uint32_t deadline){
  for(;;){
    uint8_t s = inb(D_ST);
    if(s==0xFF) return ATA_NO_DRIVE;   /* floating bus: surucu yok */
    if(!(s & ST_BSY)) return ATA_OK;
    if((int32_t)(pit_get_ticks()-deadline)>=0) return ATA_TIMEOUT;
  }
}
static int wait_drq(uint32_t deadline){
  for(;;){
    uint8_t s = inb(D_ST);
    if(s==0xFF) return ATA_NO_DRIVE;
    if(s & ST_ERR) return ATA_ERROR;
    if(s & ST_DF) return ATA_ERROR;
    if(!(s & ST_BSY) && (s & ST_DRQ)) return ATA_OK;
    if((int32_t)(pit_get_ticks()-deadline)>=0) return ATA_TIMEOUT;
  }
}
const char *ata_err_name(int c){
  switch(c){ case ATA_OK: return "OK"; case ATA_NO_DRIVE: return "YOK";
    case ATA_TIMEOUT: return "ZAMANASIMI"; case ATA_ERROR: return "DISK-HATA";
    default: return "ARG"; }
}
int ata_detect_primary(void){
  /* Hizli yoklama: status 0xFF ise kanal bos; degilse IDENTIFY ile dogrula */
  uint8_t s = inb(D_ST);
  if(s==0xFF) return 0;
  int present=0;
  uint16_t tmp[256];
  if(ata_identify(0, tmp)==ATA_OK) present|=1;
  if(ata_identify(1, tmp)==ATA_OK) present|=2;
  return present;
}
int ata_identify(uint8_t slave, uint16_t out[256]){
  if(!out || slave>1) return ATA_BAD_ARG;
  uint32_t dl = pit_get_ticks()+100;
  if(wait_bsy0(dl)!=ATA_OK) return ATA_NO_DRIVE;
  outb(D_DRV, (uint8_t)(0xA0 | (slave<<4)));
  delay400();
  if(wait_bsy0(pit_get_ticks()+100)!=ATA_OK) return ATA_NO_DRIVE;
  outb(D_SEC, 0); outb(D_LBA0, 0); outb(D_LBA1, 0); outb(D_LBA2, 0);
  outb(D_CMD, 0xEC);
  /* IDENTIFY yoksa status 0 kalir (ATAPI Command Aborted verir) */
  uint8_t s = inb(D_ST);
  if(s==0 || s==0xFF) return ATA_NO_DRIVE;
  if(wait_drq(pit_get_ticks()+100)!=ATA_OK){
    /* hata/down: portlari temizle, fail-closed */
    return ATA_ERROR;
  }
  for(int i=0;i<256;i++) out[i]=inw(D_DATA);
  delay400();
  return ATA_OK;
}
/* Faz 14: ortak aktarim govdesi — surucu biti parametreli (0=master,1=slave).
   LBA28 surucu bayti: 0xE0 | (slave<<4) | LBA27-24. Okuma/yazma disiplini
   (BSY/DRQ/ERR/DF/timeout) Faz 6.0 ile birebir aynidir. */
static int ata_xfer(uint8_t slave, uint32_t lba, uint8_t count, uint16_t *buf, int wr){
  uint32_t dl;
  unsigned sec;
  int i;
  if(!buf || count==0 || slave>1) return ATA_BAD_ARG;
  if(lba>=0x10000000u) return ATA_BAD_ARG;  /* 28-bit siniri */
  dl = pit_get_ticks()+100;
  if(wait_bsy0(dl)!=ATA_OK) return ATA_NO_DRIVE;
  outb(D_DRV, (uint8_t)(0xE0 | (slave<<4) | ((lba>>24)&0x0F)));
  delay400();
  outb(D_SEC, count);
  outb(D_LBA0, (uint8_t)(lba & 0xFF));
  outb(D_LBA1, (uint8_t)((lba>>8) & 0xFF));
  outb(D_LBA2, (uint8_t)((lba>>16) & 0xFF));
  outb(D_CMD, (uint8_t)(wr ? 0x30 : 0x20));  /* WRITE / READ SECTORS (PIO) */
  for(sec=0; sec<count; sec++){
    int r = wait_drq(pit_get_ticks()+100);
    if(r!=ATA_OK) return r;
    if(wr){ for(i=0;i<256;i++) outw(D_DATA, buf[sec*256+i]); }
    else  { for(i=0;i<256;i++) buf[sec*256+i]=inw(D_DATA); }
    delay400();
  }
  if(wr){
    /* onbellek bosaltma: surucu yazdigini dogrulasin (FLUSH 0xE7, hatasi bildirilir) */
    outb(D_CMD, 0xE7);
    if(wait_bsy0(pit_get_ticks()+100)!=ATA_OK) return ATA_TIMEOUT;
  }
  /* son durum: ERR/DF varsa bildir (sessiz yutma yok) */
  {
    uint8_t s = inb(D_ST);
    if(s & (ST_ERR|ST_DF)) return ATA_ERROR;
  }
  return ATA_OK;
}
int ata_read_lba28(uint32_t lba, uint8_t count, uint16_t *buf){
  return ata_xfer(0, lba, count, buf, 0);
}
int ata_read_lba28_ex(uint8_t slave, uint32_t lba, uint8_t count, uint16_t *buf){
  return ata_xfer(slave, lba, count, buf, 0);
}
/* Faz 10.3 — WRITE SECTORS (0x30), PIO. Okuma ile ayni disiplin: BSY bekle,
   surucu sec, sayi+LBA yaz, komut ver, her sektor DRQ bekle + kelime yaz.
   Guc-kesintisi sirasi (once veri, sonra FAT, sonra dizin) cagiranda. */
int ata_write_lba28(uint32_t lba, uint8_t count, const uint16_t *buf){
  return ata_xfer(0, lba, count, (uint16_t*)buf, 1);
}
int ata_write_lba28_ex(uint8_t slave, uint32_t lba, uint8_t count, const uint16_t *buf){
  return ata_xfer(slave, lba, count, (uint16_t*)buf, 1);
}
