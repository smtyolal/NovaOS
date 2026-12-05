#ifndef NOVA_KBD_H
#define NOVA_KBD_H
void keyboard_init(void);
int kbd_has(void);
char kbd_get(void);
int kbd_on_tick(void);   /* PIT her tick çağırır, fırtına penceresini kapatır */
int kbd_storm_active(void);
void irq1_handler(void);
#endif
