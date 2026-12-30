#include "lib/rt/evstep/tests/share.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

void share_input(lab_kit *kit, const share_order *order) {
    pump_order fixed = {.value = order->swell ? SHARE_SWELL : 0, .act = 0, .tail_bytes = order->count, .reserved = 0};
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, &fixed, sizeof fixed);
    memcpy(kit->payload + sizeof fixed, order->tails, order->count);
    kit->input = (evstep_input){.system = 0, .stored = false, .origin = NULL, .payload = kit->payload};
    kit->input.head = (ev_head){.len = testfit_u32(sizeof fixed) + order->count, .kind = PUMP_SHARE, .reserved = 0,
                                .seq = KIT_SEQ, .cause = 0, .time_us = kit_time};
}
