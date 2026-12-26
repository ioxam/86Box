#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <86box/86box.h>
#include "cpu.h"
#include <86box/timer.h>
#include <86box/nv/vid_nv_rivatimer.h>

uint64_t TIMER_USEC;
uint64_t timer_target;
uint64_t timer_target_call; /* Without the periods a timer only counts. */

/* The due time of the timer whose callback is running, in 32:32 format. */
int       timer_cb_active = 0;
uint128_t timer_cb_ts     = 0;

/*Enabled timers are stored in a linked list, with the first timer to expire at
  the head.*/
pc_timer_t *timer_head = NULL;

/* Are we initialized? */
int timer_inited = 0;

static void timer_advance_ex(pc_timer_t *timer, int start);

/* The timers that count have a list of their own, in the same order, linked
   from both ends: one that has counted mostly goes to the end. */
static pc_timer_t *timer_count_head = NULL;
static pc_timer_t *timer_count_tail = NULL;
static uint64_t    timer_count_due;
static uint64_t    timer_seq        = 0;

static void
timer_count_insert(pc_timer_t *timer)
{
    pc_timer_t *prev = timer_count_tail;

    while (prev && TIMER_LESS_THAN(timer, prev))
        prev = prev->prev;

    timer->prev = prev;
    timer->next = prev ? prev->next : timer_count_head;
    if (timer->next)
        timer->next->prev = timer;
    else
        timer_count_tail = timer;
    if (prev)
        prev->next = timer;
    else
        timer_count_head = timer;
}

static void
timer_count_remove(pc_timer_t *timer)
{
    if (timer->prev)
        timer->prev->next = timer->next;
    else
        timer_count_head = timer->next;
    if (timer->next)
        timer->next->prev = timer->prev;
    else
        timer_count_tail = timer->prev;
    timer->prev = timer->next = NULL;
}

/* When the first of them calls back. */
static void
timer_count_set_due(void)
{
    for (pc_timer_t *timer = timer_count_head; timer; timer = timer->next) {
        timer->due = timer->ts_integer + (uint64_t) ((((uint128_t) timer->step * (uint32_t) timer->left) + timer->ts_frac) >> 32);
        if ((timer == timer_count_head) || ((int64_t) (timer->due - timer_count_due) < 0))
            timer_count_due = timer->due;
    }
}

void
timer_count(pc_timer_t *timer, int *count, uint64_t step, int left)
{
    timer->count = count;
    timer->step  = step;
    timer->left  = (left > 0) ? left : 0;

    if (timer->flags & TIMER_ENABLED) {
        timer_count_set_due();
        if ((int64_t) (timer->due - timer_target_call) < 0)
            timer_target_call = timer->due;
    }
}

void
timer_enable(pc_timer_t *timer)
{
    pc_timer_t *timer_node = timer_head;

    if (timer->flags & TIMER_ENABLED)
        timer_disable(timer);

    /*What the recompiler has run past counts as armed before this one: ties go
      by the order of arming*/
    timer_sync();

    if (timer->next || timer->prev)
        fatal("timer_enable - timer->next\n");

    timer->flags |= TIMER_ENABLED;
    timer->seq = ++timer_seq;

    /*The first timer of all*/
    if ((!timer_head || TIMER_LESS_THAN(timer, timer_head)) && (!timer_count_head || TIMER_LESS_THAN(timer, timer_count_head)))
        timer_target = timer->ts_integer;

    if (timer->count != NULL) {
        timer_count_insert(timer);
        timer_count_set_due();
        if ((int64_t) (timer->due - timer_target_call) < 0)
            timer_target_call = timer->due;
        return;
    }

    if ((!timer_head && !timer_count_head) || ((int64_t) (timer->ts_integer - timer_target_call) < 0))
        timer_target_call = timer->ts_integer;

    /*List currently empty - add to head*/
    if (!timer_head) {
        timer_head = timer;
        timer->next = timer->prev = NULL;
        return;
    }

    timer_node = timer_head;

    while (1) {
        /*
           Timer expires before timer_node.
           Add to list in front of timer_node
         */
        if (TIMER_LESS_THAN(timer, timer_node)) {
            timer->next = timer_node;
            timer->prev = timer_node->prev;
            timer_node->prev = timer;
            if (timer->prev)
                timer->prev->next = timer;
            else
                timer_head = timer;
            return;
        }

        /*
           timer_node is last in the list.
           Add timer to end of list
         */
        if (!timer_node->next) {
            timer_node->next = timer;
            timer->prev = timer_node;
            return;
        }

        timer_node = timer_node->next;
    }
}

void
timer_disable(pc_timer_t *timer)
{
    if (!timer_inited || (timer == NULL) || !(timer->flags & TIMER_ENABLED))
        return;

    if (!timer->next && !timer->prev && (timer != timer_head) && (timer != timer_count_head))
        fatal("timer_disable(): Attempting to disable an isolated "
              "non-head timer incorrectly marked as enabled\n");

    timer->flags &= ~TIMER_ENABLED;
    timer->in_callback = 0;

    if (timer->count != NULL) {
        timer_count_remove(timer);
        timer_count_set_due();
        return;
    }

    if (timer->prev)
        timer->prev->next = timer->next;
    else
        timer_head = timer->next;
    if (timer->next)
        timer->next->prev = timer->prev;
    timer->prev = timer->next = NULL;
}

/* Count what is due before timer, or, if there is none, by now. Returns the
   one to call back before it, else timer. */
static pc_timer_t *
timer_count_until(pc_timer_t *timer)
{
    const uint64_t now = timer ? timer->ts_integer : (uint64_t) tsc;

    while (timer_count_head && TIMER_LESS_THAN_VAL(timer_count_head, now)) {
        pc_timer_t *first = timer_count_head;
        uint32_t    frac  = (uint32_t) first->step;

        if (timer && !TIMER_LESS_THAN(first, timer) && (TIMER_LESS_THAN(timer, first) || (timer->seq < first->seq)))
            break;
        if (first->left == 0)
            return first;

        first->left--;
        (*first->count)++;

        frac += first->ts_frac;
        first->ts_integer += (first->step >> 32) + (frac < first->ts_frac);
        first->ts_frac = frac;
        first->seq     = ++timer_seq;

        if (first->next) {
            timer_count_head       = first->next;
            timer_count_head->prev = NULL;
            timer_count_insert(first);
        }
    }

    return timer;
}

static void
timer_set_targets(void)
{
    if (timer_head && (!timer_count_head || TIMER_LESS_THAN(timer_head, timer_count_head)))
        timer_target = timer_head->ts_integer;
    else if (timer_count_head)
        timer_target = timer_count_head->ts_integer;

    if (timer_head && (!timer_count_head || ((int64_t) (timer_head->ts_integer - timer_count_due) < 0)))
        timer_target_call = timer_head->ts_integer;
    else if (timer_count_head)
        timer_target_call = timer_count_due;
}

void
timer_process(void)
{
    if (!timer_head && !timer_count_head)
        return;

    while (1) {
        pc_timer_t *timer = timer_head;

        if (timer && !TIMER_LESS_THAN_VAL(timer, (uint64_t) tsc))
            timer = NULL;

        timer = timer_count_until(timer);
        if (timer == NULL)
            break;

        timer_disable(timer);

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

    timer_set_targets();
}

static void
timer_close_list(pc_timer_t *t)
{
    /* Set all timers' prev and next to NULL so it is assured that
       timers that are not in calloc'd structs don't keep pointing
       to timers that may be in calloc'd structs. */
    while (t != NULL) {
        pc_timer_t *next = t->next;

        t->prev = t->next = NULL;
        t->flags &= ~(TIMER_ENABLED | TIMER_SPLIT);
        t->in_callback = 0;
        t->period      = 0.0;
        t              = next;
    }
}

void
timer_close(void)
{
    timer_close_list(timer_head);
    timer_close_list(timer_count_head);

    timer_count_head   = NULL;
    timer_count_tail   = NULL;
    timer_head         = NULL;
    timer_target       = 0;
    timer_target_call = 0;
    timer_inited = 0;
}

void
timer_init(void)
{
    timer_target       = 0ULL;
    timer_target_call = 0ULL;
    tsc                = 0;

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
    timer->prev        = timer->next = NULL;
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
    pc_timer_t *timer = NULL;
    /* Run timers already expired. */
#ifdef USE_DYNAREC
    if (cpu_use_dynarec) {
        update_tsc();
        update_tsc_write(new_tsc);
    }
#endif

    if (!timer_head && !timer_count_head) {
        tsc = new_tsc;
        return;
    }

    timer_count_due += new_tsc - tsc;

    for (timer = timer_head; timer; timer = timer->next)
        timer->ts_integer += new_tsc - tsc;
    for (timer = timer_count_head; timer; timer = timer->next) {
        timer->ts_integer += new_tsc - tsc;
        timer->due += new_tsc - tsc;
    }

    tsc = new_tsc;
    timer_set_targets();
}
