#include <string.h>

#include "lib/drv/framecheck/src/framecheck_internal.h"

static bool framecheck_kinds_valid(const framecheck_kinds *kinds) {
    if (kinds->system >= EV_MAX_SYSTEMS) {
        return false;
    }
    if (kinds->wanted_kind < EV_SCOPE_KINDS || kinds->done_kind < EV_SCOPE_KINDS) {
        return false;
    }
    return kinds->wanted_kind != kinds->done_kind;
}

static bool framecheck_config_valid(const framecheck_config *config) {
    if (config == NULL || config->host == NULL || config->blob == NULL || config->blob->blob == NULL) {
        return false;
    }
    return framecheck_kinds_valid(&config->kinds);
}

bool framecheck_init(framecheck *driver, const framecheck_config *config) {
    if (driver == NULL) {
        return false;
    }
    memset(driver, 0, offsetof(framecheck, work));
    if (!framecheck_config_valid(config)) {
        return false;
    }
    driver->config = *config;
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held,
                                .capacity = FRAMECHECK_DONE_BYTES};
    driver->ready = true;
    return true;
}

uint64_t framecheck_dropped_answers(const framecheck *driver) {
    return driver != NULL && driver->ready ? driver->dropped_answers : 0u;
}

uint32_t framecheck_idle_ms(const void *self) {
    const framecheck *driver = self;
    if (driver == NULL || !driver->ready) {
        return UINT32_MAX;
    }
    return drv_inlet_holding(&driver->inlet) || driver->pending_count > 0u ? 0u : UINT32_MAX;
}

void framecheck_turn(void *self, const drv_turn *turn) {
    framecheck *driver = self;
    if (driver == NULL || turn == NULL || !driver->ready) {
        return;
    }
    framecheck_answers_flush(driver);
}

bool framecheck_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops framecheck_ops = {.take = framecheck_take, .idle_ms = framecheck_idle_ms,
                                       .turn = framecheck_turn, .busy = framecheck_busy};

drv framecheck_driver(framecheck *driver) {
    return (drv){.self = driver, .ops = &framecheck_ops, .inlet = NULL};
}
