#include <string.h>

#include "lib/drv/consolelock/consolelock.h"

static bool consolelock_path_valid(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > CONSOLELOCK_PATH_MAX) {
        return false;
    }
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (path.ptr[idx] == '\0') {
            return false;
        }
    }
    return true;
}

static bool consolelock_kinds_valid(const consolelock_kinds *kinds) {
    if (kinds->system >= EV_MAX_SYSTEMS) {
        return false;
    }
    if (kinds->probe_kind < EV_SCOPE_KINDS || kinds->locked_kind < EV_SCOPE_KINDS ||
        kinds->unlocked_kind < EV_SCOPE_KINDS) {
        return false;
    }
    return kinds->probe_kind != kinds->locked_kind && kinds->probe_kind != kinds->unlocked_kind &&
           kinds->locked_kind != kinds->unlocked_kind;
}

static bool consolelock_config_valid(const consolelock_config *config) {
    if (config == NULL || config->host == NULL) {
        return false;
    }
    if (config->stat_port.ops == NULL || config->stat_port.ops->probe == NULL) {
        return false;
    }
    return consolelock_kinds_valid(&config->kinds) && consolelock_path_valid(config->lock_path);
}

bool consolelock_classify(consolelock_stat_rc stat_rc, uint32_t file_uid, uint32_t expected_uid, uint8_t *out_reason) {
    if (stat_rc == CONSOLELOCK_STAT_MISSING) {
        *out_reason = 0u;
        return false;
    }
    if (stat_rc == CONSOLELOCK_STAT_REGULAR) {
        *out_reason = file_uid == expected_uid ? CONSOLELOCK_REASON_HELD : CONSOLELOCK_REASON_WRONG_OWNER;
    } else if (stat_rc == CONSOLELOCK_STAT_PERM) {
        *out_reason = CONSOLELOCK_REASON_PERM;
    } else if (stat_rc == CONSOLELOCK_STAT_SYMLINK) {
        *out_reason = CONSOLELOCK_REASON_SYMLINK;
    } else if (stat_rc == CONSOLELOCK_STAT_NOT_REGULAR) {
        *out_reason = CONSOLELOCK_REASON_NOT_REGULAR;
    } else {
        *out_reason = CONSOLELOCK_REASON_IO;
    }
    return true;
}

static drv_push_rc consolelock_push_entry(consolelock *driver, const consolelock_pending *entry) {
    evhost_input input = {
        .system = driver->config.kinds.system,
        .kind = entry->kind,
        .len = entry->len,
        .payload = entry->payload,
    };
    return drv_inlet_push(&driver->inlet, &input);
}

static void consolelock_answers_flush(consolelock *driver) {
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) {
        return;
    }
    while (driver->pending_count > 0u && !drv_inlet_holding(&driver->inlet)) {
        consolelock_pending entry = driver->pending[driver->pending_first % CONSOLELOCK_PENDING_MAX];
        driver->pending_first = (driver->pending_first + 1u) % CONSOLELOCK_PENDING_MAX;
        driver->pending_count--;
        if (consolelock_push_entry(driver, &entry) == DRV_STOPPED) {
            return;
        }
    }
}

static void consolelock_emit(consolelock *driver, uint16_t kind, const void *payload, uint16_t len) {
    consolelock_pending entry;
    memset(&entry, 0, sizeof entry);
    entry.kind = kind;
    entry.len = len;
    if (len > 0u && len <= CONSOLELOCK_RESULT_MAX_BYTES)
        memcpy(entry.payload, payload, len);
    consolelock_answers_flush(driver);

    if (driver->pending_count >= CONSOLELOCK_PENDING_MAX) {
        if (driver->dropped_answers < UINT32_MAX)
            driver->dropped_answers++;
        return;
    }
    driver->pending[(driver->pending_first + driver->pending_count) % CONSOLELOCK_PENDING_MAX] = entry;
    driver->pending_count++;
    if (!drv_inlet_holding(&driver->inlet)) consolelock_answers_flush(driver);
}

static void consolelock_report(consolelock *driver, uint64_t probe_num, bool locked, uint8_t reason) {
    uint8_t locked_flag = locked ? 1u : 0u;
    if (driver->reported && driver->last_locked == locked_flag && driver->last_reason == reason) {
        return;
    }
    driver->reported = true;
    driver->last_locked = locked_flag;
    driver->last_reason = reason;
    if (locked) {
        consolelock_locked record = {.probe_num = probe_num, .reason = reason, .reserved = {0}};
        consolelock_emit(driver, driver->config.kinds.locked_kind, &record, CONSOLELOCK_LOCKED_BYTES);
    } else {
        consolelock_unlocked record = {.probe_num = probe_num};
        consolelock_emit(driver, driver->config.kinds.unlocked_kind, &record, CONSOLELOCK_UNLOCKED_BYTES);
    }
}

static void consolelock_run_probe(consolelock *driver, uint64_t probe_num) {
    uint32_t file_uid = 0u;
    uint8_t reason = CONSOLELOCK_REASON_IO;
    consolelock_stat_rc stat_rc = driver->config.stat_port.ops->probe(
        driver->config.stat_port.context, driver->lock_path, &file_uid);
    bool locked = consolelock_classify(stat_rc, file_uid, driver->config.expected_uid, &reason);
    consolelock_report(driver, probe_num, locked, reason);
}

void consolelock_take_delivery(consolelock *driver, const evhost_delivery *delivery) {
    consolelock_probe req;
    if (driver == NULL || !driver->ready || delivery == NULL)
        return;
    if (delivery->again || delivery->system != driver->config.kinds.system ||
        delivery->head.kind != driver->config.kinds.probe_kind)
        return;
    if (delivery->payload == NULL || delivery->head.len != sizeof req) {
        consolelock_report(driver, 0u, true, CONSOLELOCK_REASON_IO);
        return;
    }
    memcpy(&req, delivery->payload, sizeof req);
    consolelock_run_probe(driver, req.probe_num);
}

static bool consolelock_take(void *self, const evhost_delivery *delivery) {
    consolelock *driver = self;
    if (driver == NULL || !driver->ready || delivery == NULL)
        return false;
    consolelock_take_delivery(driver, delivery);
    return true;
}

void consolelock_turn_step(consolelock *driver, const drv_turn *turn) {
    if (driver == NULL || turn == NULL || !driver->ready) {
        return;
    }
    consolelock_answers_flush(driver);
}

static void consolelock_turn(void *self, const drv_turn *turn) {
    consolelock_turn_step(self, turn);
}

static uint32_t consolelock_idle_ms(const void *self) {
    const consolelock *driver = self;
    if (driver == NULL || !driver->ready) {
        return UINT32_MAX;
    }
    return drv_inlet_holding(&driver->inlet) || driver->pending_count > 0u ? 0u : UINT32_MAX;
}

static bool consolelock_busy(const void *self) {
    (void)self;
    return false;
}

bool consolelock_init(consolelock *driver, const consolelock_config *config) {
    if (driver == NULL) {
        return false;
    }
    memset(driver, 0, sizeof *driver);
    if (!consolelock_config_valid(config)) {
        return false;
    }
    driver->config = *config;
    memcpy(driver->lock_path, config->lock_path.ptr, config->lock_path.len);
    driver->lock_path[config->lock_path.len] = '\0';
    driver->lock_path_len = config->lock_path.len;
    driver->config.lock_path = (core_str_t){driver->lock_path, driver->lock_path_len};
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held, .capacity = CONSOLELOCK_RESULT_MAX_BYTES};
    driver->last_locked = 1u;
    driver->ready = true;
    return true;
}

static const drv_ops consolelock_ops = {.take = consolelock_take, .idle_ms = consolelock_idle_ms,
                                        .turn = consolelock_turn, .busy = consolelock_busy};

drv consolelock_driver(consolelock *driver) {
    return (drv){.self = driver, .ops = &consolelock_ops, .inlet = NULL};
}

bool consolelock_is_locked(const consolelock *driver) {
    return driver == NULL || !driver->ready || driver->last_locked != 0u;
}

uint8_t consolelock_last_reason(const consolelock *driver) {
    return driver != NULL && driver->ready ? driver->last_reason : CONSOLELOCK_REASON_IO;
}
