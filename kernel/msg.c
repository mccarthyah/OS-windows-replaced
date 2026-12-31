#include "types.h"
#include "gui.h"
#include "thread.h"
#include "serial.h"

/* Per-thread message queues */
#define MSG_QUEUE_SIZE 128

typedef struct mqueue {
    wmsg_t msgs[MSG_QUEUE_SIZE];
    int head, tail;
    int quit;
    int quit_code;
    int used;
    int thread_id;
} mqueue_t;

static mqueue_t queues[MAX_THREADS];
static u32 next_hwnd = 0x100;

u32 gui_alloc_hwnd(void) { return next_hwnd++; }

void msg_init(void) { for (int i = 0; i < MAX_THREADS; i++) queues[i].used = 0; }

static mqueue_t *current_queue(void)
{
    int tid = thread_current_id();
    mqueue_t *q = 0;
    for (int i = 0; i < MAX_THREADS; i++) {
        if (queues[i].used && queues[i].thread_id == tid) { q = &queues[i]; break; }
    }
    if (!q) {
        for (int i = 0; i < MAX_THREADS; i++) {
            if (!queues[i].used) {
                q = &queues[i];
                q->used = 1; q->thread_id = tid;
                q->head = q->tail = 0; q->quit = 0;
                break;
            }
        }
    }
    return q;
}

void msg_post_quit(int code)
{
    mqueue_t *q = current_queue();
    if (q) { q->quit = 1; q->quit_code = code; }
}

int msg_post(u32 hwnd, u32 msg, u32 wparam, s32 lparam)
{
    /* Post to the message queue of the thread that owns the window */
    int tid = 0;
    if (hwnd) {
        window_t *w = win_from_hwnd(hwnd);
        if (w) tid = w->id ? 0 : 0;   /* single-threaded UI for now */
    }
    mqueue_t *q = 0;
    for (int i = 0; i < MAX_THREADS; i++)
        if (queues[i].used && queues[i].thread_id == tid) { q = &queues[i]; break; }
    if (!q) {
        for (int i = 0; i < MAX_THREADS; i++)
            if (!queues[i].used) { q = &queues[i]; q->used = 1; q->thread_id = tid; q->head = q->tail = 0; q->quit = 0; break; }
    }
    if (!q) return 0;
    int next = (q->tail + 1) % MSG_QUEUE_SIZE;
    if (next == q->head) return 0;  /* full */
    q->msgs[q->tail].hwnd = hwnd;
    q->msgs[q->tail].message = msg;
    q->msgs[q->tail].wParam = wparam;
    q->msgs[q->tail].lParam = lparam;
    q->msgs[q->tail].time = get_tick_count();
    q->msgs[q->tail].x = mouse_x;
    q->msgs[q->tail].y = mouse_y;
    q->tail = next;
    return 1;
}

static int msg_match(wmsg_t *m, u32 hwnd, u32 min, u32 max)
{
    if (hwnd && m->hwnd != hwnd) return 0;
    if (min || max) {
        if (m->message < min || m->message > max) return 0;
    }
    return 1;
}

int msg_peek(wmsg_t *out, u32 hwnd, u32 min, u32 max, int remove)
{
    mqueue_t *q = current_queue();
    if (!q) return 0;
    /* GetMessage(.., 0, 0, 0) means "all messages", including WM_QUIT */
    int all = (min == 0 && max == 0);
    if (q->quit && !hwnd && (all || (min <= WM_QUIT && max >= WM_QUIT))) {
        out->hwnd = 0; out->message = WM_QUIT; out->wParam = q->quit_code; out->lParam = 0;
        out->time = get_tick_count();
        if (remove) q->quit = 0;
        return 1;
    }
    int i = q->head;
    while (i != q->tail) {
        if (msg_match(&q->msgs[i], hwnd, min, max)) {
            *out = q->msgs[i];
            if (remove) {
                /* shift remaining messages down */
                int j = i;
                while (j != q->tail) {
                    int nj = (j + 1) % MSG_QUEUE_SIZE;
                    if (nj == q->tail) break;
                    q->msgs[j] = q->msgs[nj];
                    j = nj;
                }
                q->tail = j;
            }
            return 1;
        }
        i = (i + 1) % MSG_QUEUE_SIZE;
    }
    return 0;
}

int msg_get(wmsg_t *out, u32 hwnd, u32 min, u32 max, int remove, int block)
{
    for (;;) {
        if (msg_peek(out, hwnd, min, max, remove)) return 1;
        if (!block) return 0;
        /* no blocking here: the kernel main loop pumps the GUI */
        break;
    }
    return 0;
}
