// NovaOS Faz 6.0 — ATA PIO polling surucu (salt-okunur, fail-closed)
// Arastirma: OSDev ATA_PIO_Mode + Partition_Table + Wikipedia PIO/ATA ozetleri (117 kaynak suzgeci).
// Kurallar: BSY/DRQ poll + 1sn timeout (sonsuz dongu YOK), floating-bus (0xFF) kontrolu,
// 400ns gecikme (alt-status 4 okuma), LBA28 sinirlari, IRQ yok (polling boot'ta guvenli).
#ifndef NOVA_ATA_H
#define NOVA_ATA_H
#include <stdint.h>
// Sonuc kodlari: 0=OK, bilgi sizdirmayan kisa kodlar (panic mesaji icin)
enum { ATA_OK=0, ATA_NO_DRIVE=1, ATA_TIMEOUT=2, ATA_ERROR=3, ATA_BAD_ARG=4 };
int ata_detect_primary(void);   // bit0=master, bit1=slave (0=yok)
int ata_identify(uint8_t slave, uint16_t out[256]);
int ata_read_lba28(uint32_t lba, uint8_t count, uint16_t *buf);
// count: 1..255 (0 yasak; ATA'da 0=256 anlamina gelir ama bizde yasak — belirsizlik yok)
// Faz 10.3: yazma — yalnizca VFS yazma katmani (nova_fatwr) cagirir; ayni
//   disiplin (timeout, ERR/DF denetimi). Guc-kesintisi sirasi fatwr.c'de.
int ata_write_lba28(uint32_t lba, uint8_t count, const uint16_t *buf);
// Faz 14: slave secimli aktarim (kurulum sihirbazi hedef diske yazar).
//   Eski imzasiz cagrilar master'a (slave=0) bagli kalir; davranis ayni.
int ata_read_lba28_ex(uint8_t slave, uint32_t lba, uint8_t count, uint16_t *buf);
int ata_write_lba28_ex(uint8_t slave, uint32_t lba, uint8_t count, const uint16_t *buf);
const char *ata_err_name(int code);
#endif
