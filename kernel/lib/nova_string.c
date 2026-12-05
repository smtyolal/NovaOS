/* NovaOS dize yardimcilari uygulamasi (kmain'deki tarihsel ikizin tek kaynagi). */
#include "nova_string.h"

int nova_streq(const char *a, const char *b){
  if(!a || !b) return 0;
  while(*a && *b){ if(*a != *b) return 0; a++; b++; }
  return *a == *b;
}

int nova_strstart(const char *a, const char *b){
  if(!a || !b) return 0;
  while(*b){ if(*a != *b) return 0; a++; b++; }
  return 1;
}
