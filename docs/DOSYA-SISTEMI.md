# NovaOS Dosya Sistemi (v1.0 yol haritası + VFS katmanı)

Gerçek bir işletim sisteminde dosya sistemi: salt-okunur başlangıç →
yazılabilir çekirdek → günlük/kota/kullanıcı. Bu belge sırayı kilitler.

## 1. Bugün (v0.9 — kanıtlı)

- `kernel/ata.c`: birincil IDE, LBA28, PIO polling, timeout'lu. Salt-okunur.
- `kernel/fat.c`: FAT12/16 salt-okunur. MBR + BPB aralık denetimli, zincir ≤4096,
  kök dizin ≤64 girdi, dosya ≤8KB, `bps == 512` şartı.
- Kabuk `disk/ls/cat`: doğrudan `fat_*` çağırır (tarihî bağ — VFS'e taşınacak).

## 2. VFS katmanı (v0.9.1 — BU ADIMDA EKLENDİ)

`kernel/fs/nova_vfs.h` / `nova_vfs.c`: ince bağdaştırıcı, sıfır kopya mantık.

- `nova_vfs_t`: `{ vol (struct fat_vol), part_lba, mounted }` — disksiz durumda
  `mounted == 0`, tüm çağrılar kod döner, panic YOK (fail-closed).
- `nova_vfs_mount(v, sec)`: ATA yoksa / imza yoksa / BPB bozuksa kodu yazar.
- `nova_vfs_list(v, sec, out, cap, nfound)`: kök dizin, LFN/silinmiş/etiket atlanır.
- `nova_vfs_stat(v, sec, ad, dosya)`: 8.3 eşleşme (`fat_match_83` kullanılır).
- `nova_vfs_read(v, sec, fat, fat_secs, ad, out, cap, len)`: zincir takibi,
  her adımda LBA doğrulanır, tavan aşımında DUR + kod.
- Tavanlar (`NOVA_VFS_*`): dosya 8KB, dizin 64 girdi, zincir 4096, FAT ≤32 sektör.
  Hepsi `#define`, sihir sayı yok.
- VFS global tampon TUTMAZ: 512B sektör scratch'i ve FAT önbelleğini çağıran
  verir (`kmain` zaten `secbuf` + `0x30000` FATBUF tutar). Böylece VFS saf ve
  test edilebilir kalır; çekirdek büyümesi ~1KB.
- Akışlı okuma (`nova_vfs_read_stream`, v0.9.2): aynı `nova_vfs_pump` tek
  kaynağı 512B parçalar halinde `sink` geri-çağrısına verir; kabuk `cat`
  tamponsuz basar (8KB ara tampon YOK — BSS şişmesi disiplini). Sink içinde
  VFS çağrısı yasaktır (yeniden-giriş yok). `read` de aynı pompayı
  tampon-dolduran sink ile kullanır: zincir yürütme tek kaynaktır.

## 3. Sıradaki (v1.0 — sırayla, atlama yok)

1. **Faz 10.2 — YAPILDI (v0.9.2):** kabuk VFS'e taşındı. `cmd_disk/ls/cat`
   artık `fat_*` çağırmaz; `mount_vol` ikizi silindi. `cat` akışlı okur
   (`cat_sink` yazdırma disiplini SYS_WRITE ile aynı).
2. **Faz 10.3 — YAPILDI (v1.0):** FAT yazma (`kernel/fs/nova_fatwr.*`):
   kök dizine tek dosya `create/write`. Sıra disiplini: ÖNCE veri sektörleri,
   SONRA FAT kopyaları, EN SON dizin girdisi (arada kesinti = yetim zincir,
   yarı dizin girdisi ASLA yazılmaz). Uyarı disiplini: aynı ad varsa EXISTS
   (üzerine yazma YOK), boş küme/yuva yoksa NOSPACE, hepsi kod döner.
   FAT12 nibble yazma desteklenir. Kabuk: `yaz AD.EXT metin...`.
3. **Faz 10.4 — YAPILDI (v1.0):** alt dizin + yol (`kernel/fs/nova_path.*`):
   `nova_vfs_open(path)` + `..` kaçış denetimi (kökten yukarı çıkılamaz —
   disk okumadan ÖNCE reddedilir, ERR_ESCAPE). Derinlik ≤8, bileşen ≤12.
   Dizin zincir okuma TEK KAYNAKTAN: `nova_vfs_pump_chain` (ikiz zincir kodu
   yok; dosya okuma da aynı pompaya taşındı). Kabuk: `ls YOL`, `cat`/`ac YOL`.
4. **Faz 11 — YAPILDI (v1.0):** NovaFS salt-okunur (`kernel/fs/nova_novafs.*`):
   günlüklü taslağın okunur çekirdeği. Süperblok (`NVFS`+ver+adet) + girdi
   tablosu (sonraki sektörlerde, `sektör=taban+1+i/16`) + doğrudan LBA
   koşuları (FAT zinciri YOK: basitlik). FAT ile yan yana (ayrı LBA).
   Kabuk: `novafs` (LBA 1..64 tarar, ilk bulunanı listeler). Günlük + yazma v2.0.

## 4. Kabul kuralları (dosya sistemi için)

- Yazma acik ancak disiplinli (Faz 10.3): sira veri->FAT->dizin, uzerine-yazma
  YOK, tavan 8KB; bozuk zincirde DUR + kod, asla sessiz devam yok.
- Her yeni çağrı `test.py` §15-16 + panel canlı testine girer.
- Boyut disiplini: `kernel_raw.bin ≤ 15872` bayt (40 sektör kalıbı). Aşılırsa
  önce küçültme, son çare kalıp büyütme (loader+MBR+ISO sabitleri değişir —
  Faz 9.1'i bozar, o yüzden pahalı).
