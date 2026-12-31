#include "types.h"
#include "serial.h"
#include "video.h"

#define IDT_ENTRIES 256

struct idt_entry { u16 base_lo; u16 sel; u8 zero; u8 flags; u16 base_hi; } __attribute__((packed));
struct idt_ptr { u16 limit; u32 base; } __attribute__((packed));

static struct idt_entry idt[IDT_ENTRIES];
static struct idt_ptr idtp;
extern u32 isr_stub_table[];

extern void isr_handler(u32 *r);
extern void pic_init(void);
extern void pit_init(u32 hz);
extern void kb_init(void);
extern u32 timer_ticks;

void idt_set_gate(int n, u32 base, u16 sel, u8 flags)
{
    idt[n].base_lo = base & 0xFFFF;
    idt[n].sel = sel;
    idt[n].zero = 0;
    idt[n].flags = flags;
    idt[n].base_hi = (base >> 16) & 0xFFFF;
}

void idt_init(void)
{
    for (int i = 0; i < IDT_ENTRIES; i++)
        idt_set_gate(i, 0, 0, 0);
    /* exceptions 0..31 */
    for (int i = 0; i < 32; i++)
        idt_set_gate(i, isr_stub_table[i], 0x08, 0x8E);
    /* IRQs 0..15 -> 32..47 */
    for (int i = 32; i < 48; i++)
        idt_set_gate(i, isr_stub_table[i], 0x08, 0x8E);
    /* syscall vector 48 (DPL=3) */
    idt_set_gate(48, isr_stub_table[48], 0x08, 0xEE);
    idtp.limit = sizeof(idt) - 1;
    idtp.base = (u32)&idt;
    __asm__ volatile("lidt %0"::"m"(idtp));
    pic_init();
    pit_init(100);
}

/* ---------------- PIC ---------------- */
void pic_init(void)
{
    outb(0x20, 0x11); outb(0xA0, 0x11);
    outb(0x21, 0x20); outb(0xA1, 0x28);
    outb(0x21, 0x04); outb(0xA1, 0x02);
    outb(0x21, 0x01); outb(0xA1, 0x01);
    outb(0x21, 0xFB);   /* unmask IRQ0 + cascade (IRQ2), keep others masked */
    outb(0xA1, 0xFF);
}

void pic_eoi(int irq)
{
    if (irq >= 8) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

void pic_unmask_irq(int irq)
{
    if (irq < 8) outb(0x21, inb(0x21) & ~(1 << irq));
    else outb(0xA1, inb(0xA1) & ~(1 << (irq - 8)));
}

void pic_mask_irq(int irq)
{
    if (irq < 8) outb(0x21, inb(0x21) | (1 << irq));
    else outb(0xA1, inb(0xA1) | (1 << (irq - 8)));
}

/* ---------------- PIT ---------------- */
u32 timer_ticks = 0;
static u32 timer_hz = 100;

void pit_init(u32 hz)
{
    timer_hz = hz;
    u32 div = 1193180 / hz;
    outb(0x43, 0x36);
    outb(0x40, div & 0xFF);
    outb(0x40, (div >> 8) & 0xFF);
}

u32 get_tick_count(void) { return timer_ticks; }
u32 get_tick_hz(void) { return timer_hz; }

/* ---------------- exception/IRQ dispatcher ---------------- */
struct regs {
    u32 gs, fs, es, ds;
    u32 edi, esi, ebp, esp, ebx, edx, ecx, eax;
    u32 int_no, err_code;
    u32 eip, cs, eflags, useresp, ss;
};

extern void panic(const char *msg);

void isr_handler(u32 *r_)
{
    struct regs *r = (struct regs*)r_;
    if (r->int_no < 32) {
        char buf[128];
        con_printf("\n*** CPU exception %d (err=%x) at eip=%x ***\n",
                   r->int_no, r->err_code, r->eip);
        serial_printf("\n*** EXCEPTION %d err=%x eip=%x\n", r->int_no, r->err_code, r->eip);
        panic("unhandled CPU exception");
        (void)buf;
        return;
    }
    if (r->int_no >= 32 && r->int_no < 48) {
        int irq = r->int_no - 32;
        if (irq == 0) {
            timer_ticks++;
        } else if (irq == 1) {
            extern void keyboard_irq(void);
            keyboard_irq();
        } else if (irq == 12) {
            extern void mouse_irq(void);
            mouse_irq();
        }
        pic_eoi(irq);
        return;
    }

}
