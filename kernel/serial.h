#ifndef SERIAL_H
#define SERIAL_H
#include "types.h"
void serial_init(void);
void serial_putc(char c);
void serial_puts(const char *s);
char serial_getc_nonblock(void);
void serial_printf(const char *fmt, ...);
#endif
