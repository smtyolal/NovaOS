# Kaynak katalogu (faz bazli, durum: 2026-11-27 genis süzgeç — 117 kaynak)
Toplam: 77 OSDev Wiki + 40 Wikipedia = 117 indirildi/ozetlendi (scratch/research-full/,
URL_LIST.txt + KATALOG.md + OSDEV_UYARILAR.json). Olcut: yalnizca OSDev Wiki + Wikipedia
REST + standart referanslari (Intel SDM, El Torito, FAT spec, Multiboot2). Blog/forum dislandi.
Tekrar: tools/arastir.py Faz 6/6.0/6.1/6.2/7/8 (cekirdek listeler) + tam liste burada.

## Dagilim (otomatik siniflandi)
- Faz 6 (depolama): 24 — ATA_PIO_Mode, ATAPI, Floppy, ISA_DMA, Partition_Table, FAT,
  File_Systems, VFS, Hard_Disk, IDE, PCI_IDE_Controller, AHCI, NVMe, PIO, Polling + Wiki ATA/FAT/MBR/BPB.
- Faz 7 (kullanici modu): 21 — TSS, Ring, SYSCALL, System_Calls, GDT/IDT, Interrupts,
  Exceptions, Fault, Scheduler, Context, Spinlock, Mutex, Semaphore, Multitasking.
- Faz 8 (kurumsal/surucu): 24 — PCI, USB/UHCI/OHCI/EHCI/xHCI, APIC, HPET, Serial, VGA/VBE,
  Security, Capabilities, Random, CMOS/RTC, Logging, Microkernel, Message.
- Cekirdek (1-5): 25 — Paging, Memory, Buddy/Slab/Heap, Boot/BIOS/UEFI, Multiboot, El-Torito,
  ISO, ELF, GCC, Inline, QEMU/Bochs, Debug.
- Genel: 23 — kalan Wiki ozetleri (isletim sistemi, cekirdek turleri, dosya sistemi).
Ayrinti: scratch/research-full/KATALOG.md (faz listeleri + 60 uyarı) + catalog.json.

## Faz 6 kurallari (süzgeçten çıkan fail-closed invarianlar)
- PIO her bayti CPU'dan geçirir (boot'ta ideal, multitask'te DMA'ya geç); IDENTIFY zorunlu,
  floating-bus 0xFF kontrolü şart, BSY/DRQ poll + timeout'suz bekleme YOK.
- 400ns gecikme (alt-status 4 okuma) secimden sonra şart; ERR/DF bitleri sessiz yutulmaz.
- LBA28 sınırı 0x10000000; count=0 yasak (ATA'da 256 anlamı belirsizliği önlemek için).
- MBR 55AA + BPB aralık denetimleri (bps 512/1024/2048/4096, spc 2'nin kuvveti, fats 1-2,
  media>=0xF0); FAT32 bu fazda destek-dışı (açıkça UNSUP).
- Küme zinciri <=4096 adım; kötü/son değerlerde DUR (sonsuz takip yok); LFN yok, 8.3.

## Faz 7-8 hazirlik (cekildi, uygulanacak)
- Faz 7: TSS yalnızca ring geçişinde gerekir (tek CPU ring0'da yok); syscall int 0x80,
  işaretçi doğrulama şart; ELF yükleyici + relocation Faz 7.2.
- Faz 8: PCI tarama + IDE bulma, AHCI yol haritası, capability-based güvenlik (deny-by-default
  auth.cpp'ye taşınacak), logger her eylemi kaydeder.

## Standartlar (her fazin dayanagi)
Intel SDM Cilt 1/2/3 (x86), El Torito 1.0, ISO 9660:1988, ELF gABI, Multiboot2 2.0,
IBM PC BIOS INT listesi (Ralph Brown), 8259A/8253/8042 veri sayfalari (datasheet),
Microsoft FAT spec (BPB/FAT32 ayrıntı — Faz 6.5 yazma için).
