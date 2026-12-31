#include "types.h"
#include "serial.h"
#include "video.h"

/* A simple PS/2 mouse driver (IRQ12, port 0x60/0x64).
 * Provides the cursor position in pixels for the GUI. */

#define MOUSE_DATA 0x60
#define MOUSE_CMD  0x64

int mouse_x = 320, mouse_y = 240;
int mouse_buttons = 0;   /* bit0 = left, bit1 = right */
int mouse_delta_x = 0, mouse_delta_y = 0;

static u8 mouse_cycle = 0;
static u8 mouse_packet[3];

static int mouse_wait_w(int timeout)
{
    while (timeout--) {
        if (inb(MOUSE_CMD) & 2) return 1;
    }
    return 0;
}
static int mouse_wait_r(int timeout)
{
    while (timeout--) {
        if (inb(MOUSE_CMD) & 1) return 1;
    }
    return 0;
}
static void mouse_write(u8 v)
{
    mouse_wait_w(100000);
    outb(MOUSE_CMD, 0xD4);
    mouse_wait_w(100000);
    outb(MOUSE_DATA, v);
}

void kb_init(void) { /* keyboard is IRQ1; mouse is initialized from mouse_init */ }

void mouse_init(void)
{
    mouse_wait_w(100000);
    outb(MOUSE_CMD, 0xA8);          /* enable auxiliary device */
    mouse_wait_w(100000);
    outb(MOUSE_CMD, 0x20);          /* read command byte */
    mouse_wait_r(100000);
    u8 status = inb(MOUSE_DATA) | 2;
    mouse_wait_w(100000);
    outb(MOUSE_CMD, 0x60);
    mouse_wait_w(100000);
    outb(MOUSE_DATA, status);
    mouse_write(0xF6);              /* set defaults */
    mouse_wait_r(100000);
    inb(MOUSE_DATA);
    mouse_write(0xF4);              /* enable data reporting */
    mouse_wait_r(100000);
    inb(MOUSE_DATA);
}

void mouse_irq(void)
{
    u8 status = inb(MOUSE_CMD);
    if (!(status & 0x20)) return;   /* not from mouse */
    u8 b = inb(MOUSE_DATA);
    switch (mouse_cycle) {
    case 0:
        if (!(b & 0x08)) return;    /* sync */
        mouse_packet[0] = b;
        mouse_cycle = 1;
        break;
    case 1:
        mouse_packet[1] = b;
        mouse_cycle = 2;
        break;
    case 2:
        mouse_packet[2] = b;
        mouse_cycle = 0;
        {
            int dx = mouse_packet[1] - ((mouse_packet[0] & 0x10) ? 256 : 0);
            int dy = mouse_packet[2] - ((mouse_packet[0] & 0x20) ? 256 : 0);
            /* we use "y grows downward" coordinates */
            mouse_delta_x += dx;
            mouse_delta_y -= dy;
            mouse_x += dx;
            mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_x >= v_width) mouse_x = v_width - 1;
            if (mouse_y >= v_height) mouse_y = v_height - 1;
            mouse_buttons = mouse_packet[0] & 0x07;
        }
        break;
    }
}
