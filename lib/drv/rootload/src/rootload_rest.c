#include "lib/base/core/narrow.h"
#include "lib/drv/rootload/src/rootload_internal.h"

static uint64_t now_of(const rootload_rest *rest) {
    const ports_clock_t *clock = &rest->world->mono;
    return clock->ops->now_ms(clock->ctx);
}

bool rootload_rest_out(const rootload_rest *rest) {
    const root_world *world = rest->world;
    uint64_t now = now_of(rest);
    uint64_t look_at = now + ROOTLOAD_LOOK_MS;
    while (now < rest->until_ms && !world->stopping(world->context)) {
        rest->sleep(core_at_most_u32(rest->until_ms - now, ROOTLOAD_NAP_MS));
        now = now_of(rest);
        if (now < look_at) continue;
        if (rest->is_clear(rest->context)) return true;
        look_at = now + ROOTLOAD_LOOK_MS;
    }
    return false;
}
