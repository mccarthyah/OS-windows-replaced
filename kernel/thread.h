#ifndef THREAD_H
#define THREAD_H
#include "types.h"

#define MAX_THREADS 16

typedef struct thread {
    u32 esp;            /* saved stack pointer (kernel context) */
    u32 stack_base;
    u32 stack_size;
    int state;          /* 0=free 1=ready 2=running 3=sleeping 4=zombie */
    int id;
    u32 wake_tick;
    void (*entry)(void*);
    void *arg;
    char name[24];
    struct thread *next;
} thread_t;

void thread_init(void);
thread_t *thread_create(void (*entry)(void*), void *arg, const char *name, u32 stack_size);
void thread_exit(void);
void scheduler_start(void);
void sched_tick(void);
void thread_sleep(u32 ms);
thread_t *thread_current(void);
int thread_current_id(void);
void schedule(void);
int thread_kill(thread_t *t);
void thread_yield(void);
extern u32 get_tick_count(void);
#endif
