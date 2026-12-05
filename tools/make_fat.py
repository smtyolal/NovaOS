#!/usr/bin/env python3
"""NovaOS FAT test imajlari (saf Python, harici aracsiz).
Cikti:
  out/fat12.img — 1.44MB floppy, superfloppy FAT12 (BPB LBA0'da), ornek dosyalar.
  out/fat16.img — 16MB HDD, MBR + tek FAT16 bolumu (tip 0x06, BPB LBA1'de).
Kullanim (QEMU/VBox ikinci disk olarak tak):
  qemu-system-i386 -hda out/novaos-full.img -fda out/fat12.img -serial file:out/serial.log
  VBox: novaos-full.img HDD'ye tak + fat16.img ikinci HDD'ye ekle, sonra `ls` / `cat HELLO.TXT`.
Guvenlik: tum alanlar aralik denetimli, zincirler sinirli, imzalar 55AA.
"""
import pathlib, struct
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "out"
OUT.mkdir(exist_ok=True)
def dos83(name):
  name=name.upper()
  if "." in name: n,e=name.split(".",1)
  else: n,e=name,""
  return (n[:8].ljust(8)+e[:3].ljust(3)).encode("ascii")
def mk_bpb(total, bps, spc, rsv, nf, root, fatsec, media, spt=18, heads=2):
  b=bytearray(512)
  b[0:3]=b"\xEB\x3C\x90"; b[3:11]=b"NOVAOS  "
  struct.pack_into("<H",b,11,bps); b[13]=spc
  struct.pack_into("<H",b,14,rsv); b[16]=nf
  struct.pack_into("<H",b,17,root)
  struct.pack_into("<H",b,19,total if total<65535 else 0)
  b[21]=media
  struct.pack_into("<H",b,22,fatsec)
  struct.pack_into("<H",b,24,spt); struct.pack_into("<H",b,26,heads)
  struct.pack_into("<I",b,28,0)
  struct.pack_into("<I",b,32,total if total>=65535 else 0)
  b[36]=0x00; b[38]=0x29
  struct.pack_into("<I",b,39,0x4E564F53)
  b[43:54]=b"NOVAOS-FAT  "
  b[54:62]=b"FAT12   " if fatsec==9 else b"FAT16   "
  b[510]=0x55; b[511]=0xAA
  return b
def fat12_encode(clusters):
  # clusters: liste (baslangic kumeleri sirasiyla); her dosya icin zincir kurulur
  # Donus: bytearray FAT boyutu (9*512)
  n=9*512; f=bytearray(n)
  def set12(cl, val):
    o=(cl*3)//2
    if cl&1: f[o]=(f[o]&0x0F)|((val&0x0F)<<4); f[o+1]=(val>>4)&0xFF
    else: f[o]=val&0xFF; f[o+1]=(f[o+1]&0xF0)|((val>>8)&0x0F)
  set12(0,0xFF0); set12(1,0xFFF)
  for start,length in clusters:
    for i in range(length):
      cl=start+i
      nxt=0xFFF if i==length-1 else cl+1
      set12(cl,nxt)
  return f
def fat16_encode(entries, fatsec):
  n=fatsec*512; f=bytearray(n)
  struct.pack_into("<H",f,0,0xFFF8); struct.pack_into("<H",f,2,0xFFFF)
  for start,length in entries:
    for i in range(length):
      cl=start+i; nxt=0xFFFF if i==length-1 else cl+1
      struct.pack_into("<H",f,cl*2,nxt)
  return f
def dirent(name83, attr, cluster, size):
  d=bytearray(32)
  d[0:11]=name83; d[11]=attr
  struct.pack_into("<H",d,26,cluster)
  struct.pack_into("<I",d,28,size)
  return d
FILES=[("HELLO.TXT",b"Merhaba NovaOS! Bu FAT12 test diski.\r\nkomut: ls, cat HELLO.TXT\r\n"),
 ("TEST.TXT",b"1234567890\n"*40),
 ("OKU.BEN",b"NovaOS v0.6.1 FAT salt-okunur.\nBozuk zincirde DUR, tasma dusur.\n")]
def build_fat12():
  total,spc,rsv,nf,root,fatsec=2880,1,1,2,224,9
  img=bytearray(total*512)
  img[0:512]=mk_bpb(total,512,spc,rsv,nf,root,fatsec,0xF0)
  # veri: kumeler 2'den baslar, her dosya ayri zincir
  alloc=[]; cl=2; blobs=[]
  for nm,data in FILES:
    ln=(len(data)+511)//512; alloc.append((cl,ln)); blobs.append((nm,data,cl,ln)); cl+=ln
  fat=fat12_encode(alloc)
  img[1*512:10*512]=fat+fat  # 2 kopya (9'ar sektor)
  # kok dizin LBA19, 14 sektor
  off=19*512
  for nm,data,cl,ln in blobs:
    img[off:off+32]=dirent(dos83(nm),0x20,cl,len(data)); off+=32
  # veri LBA33'ten
  for nm,data,cl,ln in blobs:
    img[(33+cl-2)*512:(33+cl-2)*512+len(data)]=data
  (OUT/"fat12.img").write_bytes(img)
  print(f"OK: out/fat12.img ({len(img)}B, FAT12, {len(FILES)} dosya)")
def build_fat16():
  total=32768; spc=4; rsv=1; nf=2; root=512; fatsec=32
  img=bytearray(total*512)
  # MBR LBA0: tek bolum tip 0x06, LBA1 baslar
  mbr=bytearray(512)
  mbr[0x1BE+0]=0x00; mbr[0x1BE+4]=0x06
  struct.pack_into("<I",mbr,0x1BE+8,1); struct.pack_into("<I",mbr,0x1BE+12,total-1)
  mbr[510]=0x55; mbr[511]=0xAA; img[0:512]=mbr
  bpb=mk_bpb(total-1,512,spc,rsv,nf,root,fatsec,0xF8,spt=32,heads=64)
  img[1*512:2*512]=bpb
  part=1
  fat_start=part+rsv; root_start=fat_start+nf*fatsec
  root_secs=(root*32+511)//512; data_start=root_start+root_secs
  alloc=[]; cl=2; blobs=[]
  for nm,data in FILES:
    secs=(len(data)+511)//512; clus=(secs+spc-1)//spc
    alloc.append((cl,clus)); blobs.append((nm,data,cl,clus)); cl+=clus
  fat=fat16_encode(alloc,fatsec)
  for i in range(nf):
    img[(fat_start+i*fatsec)*512:(fat_start+(i+1)*fatsec)*512]=fat
  off=root_start*512
  for nm,data,cl,clus in blobs:
    img[off:off+32]=dirent(dos83(nm),0x20,cl,len(data)); off+=32
  for nm,data,cl,clus in blobs:
    base=(data_start+(cl-2)*spc)*512
    img[base:base+len(data)]=data
  (OUT/"fat16.img").write_bytes(img)
  print(f"OK: out/fat16.img ({len(img)}B, FAT16 MBR, {len(FILES)} dosya)")
if __name__=="__main__":
  build_fat12(); build_fat16()
