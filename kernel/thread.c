#include "types.h"
#include "thread.h"
#include "serial.h"

#define ST_FREE 0
#define ST_READY 1
#define ST_RUNNING 2
#define ST_SLEEPING 3
#define ST_ZOMBIE 4

extern void *heap_alloc(size_t size);
extern void context_switch(u32 *old_esp, u32 new_esp);
extern void thread_entry_trampoline(void);
extern u32 get_tick_count(void);
extern u32 get_tick_hz(void);

static thread_t threads[MAX_THREADS];
static thread_t *current = 0;
static int next_id = 1;
static int sched_enabled = 0;

void thread_init(void)
{
    for (int i = 0; i < MAX_THREADS; i++) {
        threads[i].state = ST_FREE;
        threads[i].id = 0;
    }
}

thread_t *thread_current(void) { return current; }
int thread_current_id(void) { return current ? current->id : 0; }

thread_t *thread_create(void (*entry)(void*), void *arg, const char *name, u32 stack_size)
{
    if (stack_size < 4096) stack_size = 4096;
    thread_t *t = 0;
    for (int i = 0; i < MAX_THREADS; i++)
        if (threads[i].state == ST_FREE) { t = &threads[i]; break; }
    if (!t) return 0;

    u32 stack = (u32)heap_alloc(stack_size);
    if (!stack) return 0;

    t->stack_base = stack;
    t->stack_size = stack_size;
    t->state = ST_READY;
    t->id = next_id++;
    t->entry = entry;
    t->arg = arg;
    t->wake_tick = 0;
    t->next = 0;
    for (int i = 0; i < 23 && name && name[i]; i++) t->name[i] = name[i];
    t->name[23] = 0;

    /* Build initial stack for context_switch():
       context_switch pops edi, esi, ebx, ebp then RETs to the eip.
       The trampoline then pops entry and arg (pushed by us before). */
    u32 *sp = (u32*)(stack + stack_size);
    *--sp = (u32)thread_entry_trampoline; /* ret target */
    *--sp = 0;      /* ebp */
    *--sp = 0;      /* ebx */
    *--sp = 0;      /* esi */
    *--sp = 0;      /* edi */
    *--sp = (u32)arg;       /* popped by trampoline as ebx */
    *--sp = (u32)entry;     /* popped by trampoline as eax */
    t->esp = (u32)sp;
    return t;
}

void thread_exit(void)
{
    cli();
    if (current) current->state = ST_ZOMBIE;
    schedule();
    for (;;) hlt();
}

void thread_yield(void) { schedule(); }

void thread_sleep(u32 ms)
{
    u32 hz = get_tick_hz();
    cli();
    if (current) {
        current->wake_tick = get_tick_count() + (ms * hz) / 1000 + 1;
        current->state = ST_SLEEPING;
        schedule();
    }
    sti();
}

static thread_t *pick_next(void)
{
    int start = current ? (int)(current - threads) : 0;
    for (int i = 1; i <= MAX_THREADS; i++) {
        int k = (start + i) % MAX_THREADS;
        if (threads[k].state == ST_READY)
            return &threads[k];
    }
    /* nobody ready: keep running current */
    return current;
}

void schedule(void)
{
    if (!sched_enabled) return;
    u32 flags;
    __asm__ volatile("pushf; pop %0; cli":"=r"(flags)::"memory");
    thread_t *prev = current;
    thread_t *next = pick_next();
    if (!next) { __asm__ volatile("push %0; popf"::"r"(flags):"memory","cc"); return; }
    if (prev && prev->state == ST_RUNNING) prev->state = ST_READY;
    next->state = ST_RUNNING;
    current = next;
    if (prev != next) {
        context_switch(&prev->esp, next->esp);
    }
    __asm__ volatile("push %0; popf"::"r"(flags):"memory","cc");
}

void sched_tick(void)
{
    if (!sched_enabled) return;
    u32 now = get_tick_count();
    for (int i = 0; i < MAX_THREADS; i++)
        if (threads[i].state == ST_SLEEPING && (s32)(now - threads[i].wake_tick) >= 0)
            threads[i].state = ST_READY;
}

void scheduler_start(void)
{
    sched_enabled = 1;
    current = &threads[0];
    current->state = ST_RUNNING;
    current->id = 0;
}

int thread_kill(thread_t *t)
{
    if (!t || t == current) return 0;
    t->state = ST_FREE;
    return 1;
}

/* number of live threads with a given state */
int thread_count_alive(void)
{
    int n = 0;
    for (int i = 0; i < MAX_THREADS; i++)
        if (threads[i].state == ST_READY || threads[i].state == ST_RUNNING || threads[i].state == ST_SLEEPING) n++;
    return n;
}
