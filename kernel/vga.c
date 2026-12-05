#include <stdint.h>
#include <stddef.h>
#define VGA ((volatile uint16_t*)0xB8000)
#define W 80
#define H 25
static size_t cx=0, cy=0;
static uint8_t col=0x07;
void vga_clear(void){ for(int i=0;i<W*H;i++) VGA[i]=(uint16_t)(' '|(col<<8)); cx=cy=0; }
static void nl(void){ cx=0; if(++cy>=H){ cy=H-1; for(int r=0;r<H-1;r++) for(int c=0;c<W;c++) VGA[r*W+c]=VGA[(r+1)*W+c]; for(int c=0;c<W;c++) VGA[(H-1)*W+c]=(uint16_t)(' '|(col<<8)); } }
void vga_put(char ch){ if(ch=='\n'){nl();return;} VGA[cy*W+cx]=(uint16_t)((unsigned char)ch|(col<<8)); if(++cx>=W) nl(); }
void vga_write(const char*s){ for(;*s;s++) vga_put(*s); }
void vga_write_u32(unsigned v){ char b[12]; int i=0; if(v==0){ vga_put('0'); return; } while(v>0&&i<11){ b[i++]=(char)('0'+v%10); v/=10; } while(i--) vga_put(b[i]); }
