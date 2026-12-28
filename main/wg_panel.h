#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* R22. No peripheral ownership. Only the
 * display task writes the presentation state. The producer hands off
 * a page ticket together with s_ready while holding s_ready_mtx. */
typedef struct {
    uint32_t input, ready, token;
} WgTicket;

typedef struct {
    bool active, retry;
    uint32_t pending;
    WgTicket ticket;
    uint32_t key_us, number, paced;
    uint32_t staged, compose_us, send_us;
    uint32_t frames, first, failures, shown, ready_us, paint_us, sent_us;
} WgDisplay;

bool wg_first_visible(const WgDisplay *d, const uint16_t *frame, size_t pixels);
bool wg_failed(WgDisplay *d);
void wg_completed(WgDisplay *d, WgTicket ticket, bool first, uint32_t start, uint32_t end);
