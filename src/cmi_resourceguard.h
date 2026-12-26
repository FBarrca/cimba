/*
 * cmi_resourceguard.h - internal helper shared by the classes that queue
 *                       their callers at a resource guard.
 *
 * Copyright (c) FBarrca 2026.
 * Licensed under the Apache License, Version 2.0.
 */

#ifndef CIMBA_CMI_RESOURCEGUARD_H
#define CIMBA_CMI_RESOURCEGUARD_H

#include <stdbool.h>

#include "cmb_process.h"
#include "cmb_resourceguard.h"
#include "cmi_hashheap.h"

/*
 * cmi_resourceguard_may_pass - May a new caller take what is there at once?
 * A process only if nobody is ahead of it, neither queued nor granted and about
 * to wake. An event cannot stand in line, so it takes what is there. A granted
 * process that finds nothing left then waits again at its original place.
 */
static inline bool cmi_resourceguard_may_pass(const struct cmb_resourceguard *rgp)
{
    return (cmi_hashheap_is_empty(&(rgp->priority_queue)) && (rgp->in_flight == 0u))
           || (cmb_process_current() == NULL);
}

#endif /* CIMBA_CMI_RESOURCEGUARD_H */
