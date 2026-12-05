// NovaOS PCI tarama — aygit kesfi (Faz 8, salt-okunur, fail-soft)
// Katman: kernel/drv. Kullandiklari: io.h (0xCF8/0xCFC). YASAK: ekrana yazma,
//   panic, global tampon (cagiran verir). Kart yoksa bos liste doner (0 probe
//   hatasi degildir: sanal makinede PCI her zaman vardir, gercekte olmayabilir).
// Kapsam: yalnizca veriyolu 0 (32 yuva x 8 islev = 256 okuma tavani). Faz 8'de
//   IDE denetleyici bulma (sinif 0x01/0x01) + liste; BAR yazma/IRQ YOK (v2.0).
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/MIMARI.md Faz 8.
#ifndef NOVA_DRV_NOVA_PCI_H
#define NOVA_DRV_NOVA_PCI_H
#include <stdint.h>

#define NOVA_PCI_MAX_DEV 32    /* tarama sonucu tavani */

typedef struct nova_pci_dev {
  uint8_t bus, slot, func;
  uint16_t vendor, device;
  uint8_t cls, subclass, prog;
} nova_pci_dev_t;

/* Veriyolu 0'i tara: out[cap] dolar, nfound yazilir. Donus: bulunan sayisi. */
int nova_pci_scan(nova_pci_dev_t *out, int cap, int *nfound);
/* Sinifa gore ilk aygit: 0=bulundu (out dolar), -1=yok. */
int nova_pci_find_class(uint8_t cls, uint8_t sub, nova_pci_dev_t *out);
/* Tek aygitin yapilandirma sozcugu (ofset 4-bayt hizali olmali). */
uint32_t nova_pci_cfg(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off);
#endif
