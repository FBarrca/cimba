/*
 * Handing over at one instant: between the moment a guard grants a waiting
 * process and the moment that process runs, others may ask for the same thing.
 *
 * Copyright (c) FBarrca 2026.
 * Licensed under the Apache License, Version 2.0.
 */

#include <stdint.h>
#include <stdio.h>

#include "cimba.h"
#include "cmb_priorityqueue.h"

enum kind { BUFFER, OBJECTQUEUE, PRIORITYQUEUE, KINDS };
static const char *names[KINDS] = { "buffer", "objectqueue", "priorityqueue" };

static enum kind kind;
static bool getting;    /* The contested thing: content if true, else space */
static struct cmb_buffer *buffer;
static struct cmb_objectqueue *objects;
static struct cmb_priorityqueue *ranked;
static double done_at[2];

static void move(const bool get)
{
    uint64_t one = 1u;
    void *object = &one;
    int64_t sig;
    if (kind == BUFFER) {
        sig = get ? cmb_buffer_get(buffer, &one) : cmb_buffer_put(buffer, &one);
    }
    else if (kind == OBJECTQUEUE) {
        sig = get ? cmb_objectqueue_get(objects, &object)
                  : cmb_objectqueue_put(objects, object);
    }
    else {
        sig = get ? cmb_priorityqueue_get(ranked, &object)
                  : cmb_priorityqueue_put(ranked, object, 0, NULL);
    }
    cmb_assert_always(sig == CMB_PROCESS_SUCCESS);
}

/* Asks for one at t=1 (the first) or t=2 (the second) */
static void *asker(struct cmb_process *me, void *ctx)
{
    cmb_unused(me);
    const intptr_t i = (intptr_t)ctx;
    (void)cmb_process_hold(1.0 + (double)i);
    move(getting);
    done_at[i] = cmb_time();
    return NULL;
}

/* Provides two at t=2 */
static void *provider(struct cmb_process *me, void *ctx)
{
    cmb_unused(me);
    cmb_unused(ctx);
    (void)cmb_process_hold(2.0);
    move(!getting);
    move(!getting);
    return NULL;
}

/* Provides one and takes it at once, while the first asker is granted it */
static void snatch(void *subject, void *object)
{
    cmb_unused(subject);
    cmb_unused(object);
    move(!getting);
    move(getting);
}

static void provide(void *subject, void *object)
{
    cmb_unused(subject);
    cmb_unused(object);
    move(!getting);
}

static void setup(void)
{
    cmb_event_queue_initialize(0.0);
    done_at[0] = done_at[1] = -1.0;
    buffer = cmb_buffer_create();
    cmb_buffer_initialize(buffer, "Buffer", 2u);
    objects = cmb_objectqueue_create();
    cmb_objectqueue_initialize(objects, "Objects", 2u);
    ranked = cmb_priorityqueue_create();
    cmb_priorityqueue_initialize(ranked, "Ranked", 2u);
    if (!getting) {
        move(false);
        move(false);
    }
}

static void teardown(void)
{
    cmb_buffer_terminate(buffer);
    cmb_buffer_destroy(buffer);
    cmb_objectqueue_terminate(objects);
    cmb_objectqueue_destroy(objects);
    cmb_priorityqueue_terminate(ranked);
    cmb_priorityqueue_destroy(ranked);
    cmb_event_queue_terminate();
}

static struct cmb_process *spawn(cmb_process_func *func, const intptr_t i,
                                 const int64_t priority)
{
    struct cmb_process *pp = cmb_process_create();
    cmb_process_initialize(pp, "Process", func, (void *)i, priority);
    cmb_process_start(pp);
    return pp;
}

static void reap(struct cmb_process *pp)
{
    cmb_assert_always(cmb_process_status(pp) == CMB_PROCESS_FINISHED);
    cmb_process_terminate(pp);
    cmb_process_destroy(pp);
}

/* Two are provided and two are wanted, so nobody is left waiting. The second
 * asker outranks the first one's wakeup, so it asks before that one has run. */
static void test_leftovers(void)
{
    setup();
    struct cmb_process *p = spawn(provider, 0, 9);
    struct cmb_process *a = spawn(asker, 0, 0);
    struct cmb_process *b = spawn(asker, 1, 5);
    cmb_event_queue_execute();
    cmb_assert_always(done_at[0] == 2.0);
    cmb_assert_always(done_at[1] == 2.0);
    reap(p);
    reap(a);
    reap(b);
    teardown();
}

/* An event cannot wait, so it takes what is there. The asker waits again. */
static void test_event(void)
{
    setup();
    struct cmb_process *a = spawn(asker, 0, 0);
    (void)cmb_event_schedule(snatch, NULL, NULL, 2.0, 0);
    (void)cmb_event_schedule(provide, NULL, NULL, 3.0, 0);
    cmb_event_queue_execute();
    cmb_assert_always(done_at[0] == 3.0);
    reap(a);
    teardown();
}

int main(void)
{
    cmb_logger_flags_off(CMB_LOGGER_INFO);
    cmb_random_initialize(1u);
    for (kind = BUFFER; kind < KINDS; kind++) {
        for (int side = 0; side < 2; side++) {
            getting = (side == 0);
            printf("%s, %s\n", names[kind], getting ? "getting" : "putting");
            fflush(stdout);
            test_leftovers();
            test_event();
        }
    }
    cmb_random_terminate();
    return 0;
}
