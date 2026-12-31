#include "types.h"
#include "serial.h"
#include "kbd.h"

/* US scancode set 1 */
static const char scancode_ascii[128] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,'a','s','d','f','g','h','j','k','l',';','\'','`',
    0,'\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' ', 0,
    0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};
static const char scancode_shift[128] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+', '\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,'A','S','D','F','G','H','J','K','L',':','"','~',
    0,'|','Z','X','C','V','B','N','M','<','>','?', 0,
    '*', 0, ' ', 0,
    0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
};

#define KBD_BUF_SIZE 256
static volatile u8 kbd_buf[KBD_BUF_SIZE];
static volatile u32 kbd_head = 0, kbd_tail = 0;
static u8 shift_state = 0;
static u8 key_down[128];

/* extended scancode state */
static int ext_pending = 0;

static void kbd_push(u8 c)
{
    u32 next = (kbd_head + 1) % KBD_BUF_SIZE;
    if (next != kbd_tail) { kbd_buf[kbd_head] = c; kbd_head = next; }
}

static const u8 sc_arrow_map[8] = {
    0x48 /*up*/, 0x4B /*left*/, 0x4D /*right*/, 0x50 /*down*/,
    0x47 /*home*/, 0x4F /*end*/, 0x49 /*pgup*/, 0x51 /*pgdn*/
};

void keyboard_irq(void)
{
    u8 sc = inb(0x60);
    if (sc == 0xE0) { ext_pending = 1; return; }
    if (ext_pending) {
        ext_pending = 0;
        if (sc < 0x80) {
            key_down[sc] = 1;
            switch (sc) {
            case 0x48: kbd_push(K_UP); break;
            case 0x50: kbd_push(K_DOWN); break;
            case 0x4B: kbd_push(K_LEFT); break;
            case 0x4D: kbd_push(K_RIGHT); break;
            case 0x47: kbd_push(K_HOME); break;
            case 0x4F: kbd_push(K_END); break;
            case 0x49: kbd_push(K_PGUP); break;
            case 0x51: kbd_push(K_PGDN); break;
            case 0x53: kbd_push(K_DEL); break;
            case 0x1C: kbd_push('\n'); break;    /* keypad enter */
            }
        } else {
            key_down[sc & 0x7F] = 0;
        }
        return;
    }
    if (sc == 0x2A || sc == 0x36) { shift_state |= 1; key_down[sc] = 1; return; }
    if (sc == 0xAA || sc == 0xB6) { shift_state &= ~1; key_down[sc & 0x7F] = 0; return; }
    if (sc == 0x1D) { shift_state |= 2; key_down[sc] = 1; return; }  /* ctrl */
    if (sc == 0x9D) { shift_state &= ~2; key_down[sc & 0x7F] = 0; return; }
    if (sc == 0x38) { shift_state |= 4; key_down[sc] = 1; return; }  /* alt */
    if (sc == 0xB8) { shift_state &= ~4; key_down[sc & 0x7F] = 0; return; }
    if (sc < 0x80) {
        key_down[sc] = 1;
        char c = (shift_state & 1) ? scancode_shift[sc] : scancode_ascii[sc];
        if (c) kbd_push((u8)c);
    } else {
        key_down[sc & 0x7F] = 0;
    }
}

int kbd_available(void) { return kbd_head != kbd_tail; }

int kbd_getchar(void)
{
    if (kbd_head == kbd_tail) return -1;
    u8 c = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1) % KBD_BUF_SIZE;
    return c;
}

int kbd_shifts(void) { return shift_state; }
int kbd_is_down(int sc) { return sc < 128 ? key_down[sc] : 0; }
