#include "lib/drv/exports/exports.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/exports/src/exports_internal.h"

static bool kinds_apart(const exports_kinds *kinds) {
    if (kinds->system >= EV_MAX_SYSTEMS || kinds->write_kind == kinds->written_kind) return false;
    return kinds->drop_kind != kinds->write_kind && kinds->drop_kind != kinds->written_kind;
}

static bool config_valid(const exports_config *config) {
    if (config == NULL || config->host == NULL || config->store == NULL) return false;
    if (config->source.ops == NULL || config->source.ops->make == NULL || config->mono.ops == NULL) return false;
    if (config->store->ready && config->store->config.part_bytes < EXPORT_BYTES_LIMIT) return false;
    return kinds_apart(&config->kinds);
}

bool exports_init(exports *driver, const exports_config *config) {
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (!config_valid(config)) return false;
    driver->config = *config;
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held, .capacity = EXPORT_WRITTEN_BYTES};
    exports_empty(driver);
    driver->ready = true;
    return true;
}

bool exports_full(const exports *driver) {
    return driver->pending_count >= EXPORTS_ANSWERS;
}

static drv_push_rc push(exports *driver, const export_written *record) {
    evhost_input input = {.system = driver->config.kinds.system, .kind = driver->config.kinds.written_kind,
                          .len = EXPORT_WRITTEN_BYTES, .payload = record};
    return drv_inlet_push(&driver->inlet, &input);
}

void exports_flush(exports *driver) {
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) return;
    while (driver->pending_count > 0 && !drv_inlet_holding(&driver->inlet)) {
        export_written record = driver->pending[driver->pending_first];
        driver->pending_first = (driver->pending_first + 1u) % EXPORTS_ANSWERS;
        driver->pending_count--;
        if (push(driver, &record) == DRV_STOPPED) return;
    }
}

void exports_answer(exports *driver, const export_written *record) {
    driver->pending[(driver->pending_first + driver->pending_count) % EXPORTS_ANSWERS] = *record;
    driver->pending_count++;
    exports_flush(driver);
}

static uint32_t exports_idle(const void *self) {
    const exports *driver = self;
    if (driver == NULL || !driver->ready) return UINT32_MAX;
    if (!driver->low_space && (drv_inlet_holding(&driver->inlet) || driver->pending_count > 0)) return 0;
    return exports_owed_wait(driver);
}

static void exports_turn(void *self, const drv_turn *turn) {
    exports *driver = self;
    if (driver == NULL || turn == NULL || !driver->ready) return;
    driver->low_space = turn->low_space;
    exports_flush(driver);
    exports_owed_turn(driver);
}

static bool exports_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops exports_ops = {.take = exports_take, .idle_ms = exports_idle,
                                    .turn = exports_turn, .busy = exports_busy};

drv exports_driver(exports *driver) {
    return (drv){.self = driver, .ops = &exports_ops};
}
