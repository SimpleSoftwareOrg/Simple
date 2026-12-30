#include <string.h>

#include "lib/io/httpsx/src/internal.h"

static uint64_t phase_now(const httpsx_obj_t *obj) {
    return obj->cfg.clock.ops->now_ms(obj->cfg.clock.ctx);
}

static uint32_t phase_sum(uint32_t before, uint64_t more) {
    uint32_t added = more > UINT32_MAX ? UINT32_MAX : more & UINT32_MAX;
    return added > UINT32_MAX - before ? UINT32_MAX : before + added;
}

void httpsx_phase_begin(httpsx_obj_t *obj) {
    memset(&obj->spent, 0, sizeof obj->spent);
    obj->phase = HTTPSX_PHASE_HANDSHAKE;
    obj->phase_began_ms = phase_now(obj);
}

void httpsx_phase_enter(httpsx_obj_t *obj, httpsx_phase next) {
    uint64_t now = phase_now(obj);
    uint32_t *millis = &obj->spent.millis[obj->phase];
    if (now > obj->phase_began_ms) *millis = phase_sum(*millis, now - obj->phase_began_ms);
    obj->phase = next;
    obj->phase_began_ms = now;
}
