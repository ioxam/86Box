#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <86box/86box.h>
#include "cpu.h"
#include <86box/timer.h>
#include <86box/nv/vid_nv_rivatimer.h>

uint64_t TIMER_USEC;
uint64_t timer_target;

/* The due time of the timer whose callback is running, in 32:32 format. */
int       timer_cb_active = 0;
uint128_t timer_cb_ts     = 0;

/*Enabled timers are stored in an array sorted by timestamp, with the first timer
  to expire at the end, as most insertions are near it. The timestamps are copied
  so that an insertion does not have to read the other timers.*/
typedef struct timer_entry_t {
    uint64_t    ts_integer;
    uint32_t    ts_frac;
    pc_timer_t *timer;
} timer_entry_t;

static timer_entry_t *timer_queue = NULL;
static int            timer_count = 0;
static int            timer_size  = 0;

/* Are we initialized? */
int timer_inited = 0;

static void timer_advance_ex(pc_timer_t *timer, int start);

void
timer_enable(pc_timer_t *timer)
{
    int pos;

    if (timer->flags & TIMER_ENABLED)
        timer_disable(timer);

    /*Not disabled if the timers are not initialized.*/
    if (timer->flags & TIMER_ENABLED)
        fatal("timer_enable(): Timer is still enabled\n");

    timer->flags |= TIMER_ENABLED;

    if (timer_count == timer_size) {
        timer_size  = timer_size ? (timer_size * 2) : 64;
        timer_queue = realloc(timer_queue, timer_size * sizeof(timer_entry_t));
        if (timer_queue == NULL)
            fatal("timer_enable(): Out of memory\n");
    }

    /*Move up the entries that expire before this timer or at the same time.*/
    for (pos = timer_count; pos > 0; pos--) {
        if (TIMER_LESS_THAN(timer, &timer_queue[pos - 1]))
            break;
        timer_queue[pos] = timer_queue[pos - 1];
    }

    timer_queue[pos].ts_integer = timer->ts_integer;
    timer_queue[pos].ts_frac    = timer->ts_frac;
    timer_queue[pos].timer      = timer;

    if (pos == timer_count)
        timer_target = timer->ts_integer;
    timer_count++;
}

void
timer_disable(pc_timer_t *timer)
{
    int pos;

    if (!timer_inited || (timer == NULL) || !(timer->flags & TIMER_ENABLED))
        return;

    for (pos = timer_count - 1; pos >= 0; pos--) {
        if (timer_queue[pos].timer == timer)
            break;
    }

    if (pos < 0)
        fatal("timer_disable(): Attempting to disable a timer incorrectly "
              "marked as enabled\n");

    timer->flags &= ~TIMER_ENABLED;
    timer->in_callback = 0;

    timer_count--;
    memmove(&timer_queue[pos], &timer_queue[pos + 1], (timer_count - pos) * sizeof(timer_entry_t));
}

void
timer_process(void)
{
    while ((timer_count > 0) && TIMER_LESS_THAN_VAL(&timer_queue[timer_count - 1], (uint64_t) tsc)) {
        pc_timer_t *timer = timer_queue[--timer_count].timer;

        timer->flags &= ~TIMER_ENABLED;

        if (timer->flags & TIMER_SPLIT)
            timer_advance_ex(timer, 0);   /* We're splitting a > 1 s period into
                                             multiple <= 1 s periods. */
        else if (timer->callback != NULL) {
            /*
               Make sure it's not NULL, so that we can
               have a NULL callback when no operation
               is needed.
             */
            const int       was_active = timer_cb_active;
            const uint128_t was_ts     = timer_cb_ts;

            timer_cb_active    = 1;
            timer_cb_ts        = ((uint128_t) timer->ts_integer << 32) | timer->ts_frac;
            timer->in_callback = 1;
            timer->callback(timer->priv);
            timer->in_callback = 0;
            timer_cb_active    = was_active;
            timer_cb_ts        = was_ts;
        }
    }

    if (timer_count > 0)
        timer_target = timer_queue[timer_count - 1].ts_integer;
}

void
timer_close(void)
{
    /* Timers that are not in calloc'd structs must not stay marked as
       enabled. */
    for (int i = 0; i < timer_count; i++) {
        pc_timer_t *t = timer_queue[i].timer;

        t->flags &= ~(TIMER_ENABLED | TIMER_SPLIT);
        t->in_callback = 0;
        t->period      = 0.0;
    }

    timer_count  = 0;
    timer_target = 0;
    timer_inited = 0;
}

void
timer_init(void)
{
    timer_target = 0ULL;
    tsc          = 0;

    /* Initialise the CPU-independent timer */
    rivatimer_init();

    timer_inited = 1;
}

void
timer_add(pc_timer_t *timer, void (*callback)(void *priv), void *priv, int start_timer)
{
    memset(timer, 0, sizeof(pc_timer_t));

    timer->callback    = callback;
    timer->in_callback = 0;
    timer->priv        = priv;
    timer->flags       = 0;
    if (start_timer)
        timer_set_delay_u64(timer, 0);
}

/* The API for big timer periods starts here. */
void
timer_stop(pc_timer_t *timer)
{
    if (!timer_inited || (timer == NULL))
        return;

    timer->period = 0.0;
    if (timer->flags & TIMER_ENABLED)
        timer_disable(timer);
    timer->flags &= ~TIMER_SPLIT;
    timer->in_callback = 0;
}

static void
timer_do_period(pc_timer_t *timer, uint64_t period, int start)
{
    if (!timer_inited || (timer == NULL))
        return;

    if (start)
        timer_set_delay_u64(timer, period);
    else
        timer_advance_u64(timer, period);
}

static void
timer_advance_ex(pc_timer_t *timer, int start)
{
    if (!timer_inited || (timer == NULL))
        return;

    if (timer->period > MAX_USEC) {
        timer_do_period(timer, MAX_USEC64 * TIMER_USEC, start);
        timer->period -= MAX_USEC;
        timer->flags |= TIMER_SPLIT;
    } else {
        if (timer->period > 0.0)
            timer_do_period(timer, (uint64_t) (timer->period * ((double) TIMER_USEC)), start);
        else
            timer_disable(timer);
        timer->period = 0.0;
        timer->flags &= ~TIMER_SPLIT;
    }
}

static void
timer_on(pc_timer_t *timer, double period, int start)
{
    if (!timer_inited || (timer == NULL))
        return;

    timer->period = period;
    timer_advance_ex(timer, start);
}

void
timer_on_auto(pc_timer_t *timer, double period)
{
    if (!timer_inited || (timer == NULL))
        return;

    if (period > 0.0)
        /* If the timer is in the callback, signal that, so that timer_advance_u64()
           is used instead of timer_set_delay_u64(). */
        timer_on(timer, period, (timer->period <= 0.0) && !timer->in_callback);
    else
        timer_stop(timer);
}

void
timer_set_new_tsc(uint64_t new_tsc)
{
    /* Run timers already expired. */
#ifdef USE_DYNAREC
    if (cpu_use_dynarec) {
        update_tsc();
        update_tsc_write(new_tsc);
    }
#endif

    for (int i = 0; i < timer_count; i++) {
        timer_entry_t *entry = &timer_queue[i];

        entry->ts_integer += new_tsc - (uint64_t) tsc;
        entry->timer->ts_integer = entry->ts_integer;
    }

    if (timer_count > 0)
        timer_target = timer_queue[timer_count - 1].ts_integer;

    tsc = new_tsc;
}
