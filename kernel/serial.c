#include "types.h"
#include "serial.h"

#define COM1 0x3F8

void serial_init(void)
{
    outb(COM1+1, 0x00);
    outb(COM1+3, 0x80);
    outb(COM1+0, 0x01);
    outb(COM1+1, 0x00);
    outb(COM1+3, 0x03);
    outb(COM1+2, 0xC7);
    outb(COM1+4, 0x0B);
    outb(COM1+1, 0x01);
}

static int tx_ready(void){ return inb(COM1+5) & 0x20; }
static int rx_ready(void){ return inb(COM1+5) & 0x01; }

void serial_putc(char c)
{
    int guard = 100000;
    while (!tx_ready() && guard--) {}
    outb(COM1, (u8)c);
}

void serial_puts(const char *s) { while (*s) serial_putc(*s++); }

char serial_getc_nonblock(void)
{
    if (!rx_ready()) return 0;
    return (char)inb(COM1);
}

static void s_num(u32 v, int base, int width, char pad)
{
    char buf[32]; int n = 0;
    if (v == 0) buf[n++] = '0';
    while (v) { int d = v % base; buf[n++] = d < 10 ? '0'+d : 'a'+d-10; v /= base; }
    while (n < width) buf[n++] = pad;
    while (n) serial_putc(buf[--n]);
}

void serial_printf(const char *fmt, ...)
{
    u32 *args = (u32*)(&fmt) + 1;
    int ai = 0;
    for (; *fmt; fmt++) {
        if (*fmt != '%') { serial_putc(*fmt); continue; }
        fmt++;
        char pad = ' '; int width = 0;
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') { width = width*10 + (*fmt - '0'); fmt++; }
        switch (*fmt) {
        case 'd': s_num((u32)args[ai++], 10, width, pad); break;
        case 'u': s_num(args[ai++], 10, width, pad); break;
        case 'x': s_num(args[ai++], 16, width, pad); break;
        case 's': serial_puts((const char*)args[ai++]); break;
        case 'c': serial_putc((char)args[ai++]); break;
        case '%': serial_putc('%'); break;
        default: serial_putc('%'); serial_putc(*fmt); break;
        }
    }
}
