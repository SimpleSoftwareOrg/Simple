#include <string.h>

#include "lib/mod/clock/catalog/clockwake.h"

static void post(ev_out *out, uint16_t kind, uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    unsigned char *place = ev_reserve(out, kind, sizeof wake);
    if (place == NULL) return;
    memcpy(place, &wake, sizeof wake);
    ev_commit(out);
}

void clockwake_after_tick(ev_out *out, uint16_t kind, clockwake_need need, const clock_tick *tick) {
    if (need.seconds == 0) return;
    post(out, kind, need.seconds, tick->at_s);
}

void clockwake_after_step(ev_out *out, uint16_t kind, clockwake_need need, uint32_t wake_s) {
    if (need.seconds == 0) return;
    if (wake_s != 0 && need.seconds >= wake_s) return;
    post(out, kind, need.data_time ? need.seconds : 1u, 0);
}

void clockwake_after_start(ev_out *out, uint16_t kind, clockwake_need need) {
    if (need.seconds == 0) return;
    post(out, kind, need.seconds, 0);
}
