// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// One frame in flight. A store of READY publishes a complete image and
// tween. Only the panel owner releases READY, after the R47 transfer fence.
// The worker may reclaim an unstarted composition when a page is needed
// or the UI is parking. Once claimed, only its owner can complete it.
enum { DV_MAIL_FREE, DV_MAIL_READY, DV_MAIL_QUEUED, DV_MAIL_DRAWING };
static inline bool dv_claim_mail(unsigned *state)
{
    unsigned queued=DV_MAIL_QUEUED;
    return __atomic_compare_exchange_n(state,&queued,DV_MAIL_DRAWING,false,
                                      __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
