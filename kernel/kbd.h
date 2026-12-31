#ifndef KBD_H
#define KBD_H
#include "types.h"
/* "extended" key codes pushed into the ascii stream */
#define K_UP    0x80
#define K_DOWN  0x81
#define K_LEFT  0x82
#define K_RIGHT 0x83
#define K_HOME  0x84
#define K_END   0x85
#define K_PGUP  0x86
#define K_PGDN  0x87
#define K_DEL   0x88
void kb_init(void);
void keyboard_irq(void);
int kbd_available(void);
int kbd_getchar(void);
int kbd_shifts(void);
int kbd_is_down(int sc);
#endif
