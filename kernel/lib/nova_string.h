// NovaOS cekirdek dize yardimcilari — libc YOK, tasmaya kapali karsilastirma
// Katman: kernel/lib. Kullandiklari: hicbir sey (<stddef.h> disinda).
// Gerekce: kabuk eslesmeleri (help/ver/disk/ls/cat) tek gercek kaynaktan gelsin.
#ifndef NOVA_LIB_NOVA_STRING_H
#define NOVA_LIB_NOVA_STRING_H

/* 1=esit, 0=degil. NUL'da durur; boy siniri yok (girdiler zaten satir tamponlu). */
int nova_streq(const char *a, const char *b);
/* 1=a, b ile basliyor; 0=baslamiyor. */
int nova_strstart(const char *a, const char *b);
#endif
