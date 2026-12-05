/* NovaOS PCI uygulamasi: tip-1 yapilandirma erisimi (0xCF8 adres + 0xCFC veri).
   Yalniz okuma; yazma YOK. vendor==0xFFFF = bos yuva (atla). Cok-islevli bit
   (baslik tipi bit7) yoksa islev 1..7 taranmaz (bos tarama disiplini). */
#include "nova_pci.h"
#include "../io.h"

uint32_t nova_pci_cfg(uint8_t bus, uint8_t slot, uint8_t func, uint8_t off){
  uint32_t addr;
  if(slot >= 32 || func >= 8) return 0xFFFFFFFFu;
  off &= 0xFCu;
  addr = 0x80000000u | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) |
         ((uint32_t)func << 8) | off;
  outl(0xCF8, addr);
  return inl(0xCFC);
}

int nova_pci_scan(nova_pci_dev_t *out, int cap, int *nfound){
  int toplam = 0;
  uint8_t slot, func;
  if(!out || cap <= 0) return 0;
  for(slot = 0; slot < 32; slot++){
    uint32_t id0 = nova_pci_cfg(0, slot, 0, 0);
    uint8_t mf;
    if((id0 & 0xFFFFu) == 0xFFFFu) continue;  /* bos yuva */
    mf = (uint8_t)((nova_pci_cfg(0, slot, 0, 0x0E) >> 16) & 0x80u);
    for(func = 0; func < 8; func++){
      uint32_t id, cl;
      nova_pci_dev_t *d;
      if(func > 0 && !mf) break;
      id = nova_pci_cfg(0, slot, func, 0);
      if((id & 0xFFFFu) == 0xFFFFu) continue;
      if(toplam >= cap || toplam >= NOVA_PCI_MAX_DEV) break;
      d = &out[toplam];
      cl = nova_pci_cfg(0, slot, func, 0x08);
      d->bus = 0;
      d->slot = slot;
      d->func = func;
      d->vendor = (uint16_t)(id & 0xFFFFu);
      d->device = (uint16_t)((id >> 16) & 0xFFFFu);
      d->prog = (uint8_t)((cl >> 8) & 0xFFu);
      d->subclass = (uint8_t)((cl >> 16) & 0xFFu);
      d->cls = (uint8_t)((cl >> 24) & 0xFFu);
      toplam++;
    }
  }
  if(nfound) *nfound = toplam;
  return toplam;
}

int nova_pci_find_class(uint8_t cls, uint8_t sub, nova_pci_dev_t *out){
  nova_pci_dev_t buf[NOVA_PCI_MAX_DEV];
  int n = 0, i;
  nova_pci_scan(buf, NOVA_PCI_MAX_DEV, &n);
  for(i = 0; i < n; i++){
    if(buf[i].cls == cls && buf[i].subclass == sub){
      if(out) *out = buf[i];
      return 0;
    }
  }
  return -1;
}
