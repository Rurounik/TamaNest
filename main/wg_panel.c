/* Wonder Garden presentation bookkeeping. The same R19 panel transport
 * used by the other colour games is the only transport in this build. */
#include "wg_panel.h"

bool wg_first_visible(const WgDisplay *d,const uint16_t *p,size_t n)
{
    /* The zeroed startup canvas must not count as a visible game frame.
     * Scan only until the first coloured pixel of the first real image. */
    if (__atomic_load_n(&d->first,__ATOMIC_RELAXED)) return false;
    for (size_t i=0;i<n;i++) if (p[i]) return true;
    return false;
}

bool wg_failed(WgDisplay *d)
{
    /* Allow one immediate full redraw. If even a blocking retry fails,
     * leave the frame dirty for the next normal request without a loop. */
    __atomic_add_fetch(&d->failures,1u,__ATOMIC_RELAXED);
    const bool again=!d->retry;
    d->retry=true;
    return again;
}

void wg_completed(WgDisplay *d,WgTicket t,bool first,uint32_t start,uint32_t end)
{
    d->retry=false;
    uint32_t frame=__atomic_add_fetch(&d->frames,1u,__ATOMIC_RELAXED);
    if (first) __atomic_store_n(&d->first,frame,__ATOMIC_RELEASE);
    if (t.token) {
        __atomic_store_n(&d->ready_us,t.ready-t.input,__ATOMIC_RELAXED);
        __atomic_store_n(&d->paint_us,end-start,__ATOMIC_RELAXED);
        __atomic_store_n(&d->sent_us,end-t.input,__ATOMIC_RELAXED);
        __atomic_store_n(&d->shown,t.token,__ATOMIC_RELEASE);
    }
}
