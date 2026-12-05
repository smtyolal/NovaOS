/* NovaOS HOST kabuk benzetimi (v0.1) — Linux'ta stdio ile derlenir, hedefte CALISMAZ.
   Hedef kabuk: cekirdekteki satir kabugu (kernel/kmain.c run_line) + v1.0'da apps/.
   Bkz: docs/ADLANDIRMA.md §6 uyumluluk tablosu. 256 bayt sınır, taşmaya kapalı. */
#include <stdio.h>
#include <string.h>
int main(void){
  char line[256];
  printf("NovaOS shell v0.1 — komut: help, ver, clear, reboot\n");
  for(;;){
    printf("nova> ");
    if(!fgets(line,sizeof line,stdin)) break;
    line[strcspn(line,"\r\n")]=0;
    if(!strcmp(line,"help")) puts("help, ver, clear, reboot");
    else if(!strcmp(line,"ver")) puts("NovaOS v0.2 (cekirdek) + shell v0.1");
    else if(!strcmp(line,"clear")) printf("\033[2J\033[H");
    else if(!strcmp(line,"reboot")) { puts("Yeniden baslatiliyor..."); break; }
    else if(line[0]) printf("bilinmeyen: %.32s\n", line);
  }
  return 0;
}
