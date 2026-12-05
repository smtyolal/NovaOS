// NovaOS masaustu — metin kipli calisma ortami (Faz 13)
// Katman: kernel/ui. Kullandiklari: nova_console + nova_win + nova_mouse +
//   pit (saat) + keyboard (kbd_has/kbd_get). YASAK: disk erisimi, bellek ayirma.
// Duzen: ust cubuk (ad + saat + fare) + uygulama menusu + icerik penceresi +
//   alt ipucu. Klavye birincil (1-4 sec, yukari/asagi, Enter, q=cikis); fare
//   varsa imlec menuyu vurgular, sol tik acar. Klavyesiz fare, faresiz klavye
//   tek basina yeter (ikisi de yoksa masaustu acilmaz — fail-soft).
// Kabuk uygulamasi: mini-komut (yardim/ver/saat/cikis); agir is yok.
// Adlandirma: docs/ADLANDIRMA.md. Gerekce: docs/ARAYUZ.md Faz 13.
#ifndef NOVA_UI_NOVA_DESK_H
#define NOVA_UI_NOVA_DESK_H

/* Modal masaustu: q ile cikilir. Donus: 0=normal cikis, -1=giris yok. */
int nova_desk_run(void);

#endif
