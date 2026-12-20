#pragma once
#include <stdbool.h>

/* Only wrap the synchronous nimble_port_init() of a native NestIR session.
 * Keep the SDK's original controller budget in MyMeets, 4U and other modes. */
#define NEST_BT_PEER_ACTIVITIES 6u
void nest_bt_budget_begin(void);
bool nest_bt_budget_end(void); /* true only if controller init accepted >= 6 */
