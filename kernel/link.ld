/* NovaOS v0.4 link: cekirdek 0x10000'e yuklenir, giris kentry */
ENTRY(kentry)
SECTIONS {
  . = 0x10000;
  _code_start = .;
  .text : { *(.text*) }
  _code_end = .;
  _rodata_start = .;
  .rodata : { *(.rodata*) *(.rodata.*) }
  _rodata_end = .;
  .data : { *(.data*) }
  .bss : { *(COMMON) *(.bss*) }
  _bss_start = ADDR(.bss);
  _bss_end = ADDR(.bss) + SIZEOF(.bss);
  _heap_guard = .;
}
