#include <string.h>

#include "lib/drv/pageread/src/pageread_internal.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/pageread/src/pageread_narrow.h"

static bool pageread_ports_given(const pageread_config *config) {
    return config->host != NULL && config->sys != NULL && config->mono.ops != NULL &&
           config->mono.ops->now_ms != NULL;
}

static bool pageread_path_fits(const core_str_t path) {
    return path.ptr != NULL && path.len > 0u && path.len <= QMP_SOCKET_PATH_MAX;
}

static bool pageread_kinds_fit(const pageread_kinds *kinds) {
    bool own = kinds->wanted_kind >= EV_SCOPE_KINDS && kinds->cancel_kind >= EV_SCOPE_KINDS &&
               kinds->done_kind >= EV_SCOPE_KINDS;
    bool distinct = kinds->wanted_kind != kinds->cancel_kind && kinds->wanted_kind != kinds->done_kind &&
                    kinds->cancel_kind != kinds->done_kind;
    return own && distinct && kinds->system < EV_MAX_SYSTEMS;
}

static bool pageread_config_valid(const pageread_config *config) {
    return pageread_ports_given(config) && pageread_path_fits(config->socket_path) &&
           pageread_kinds_fit(&config->kinds);
}

static bool pageread_line_init(pageread *driver) {
    qmp_io_config line = {driver->config.sys, driver->config.sys_context, driver->received, sizeof driver->received};
    return qmp_io_init(&driver->line, &line);
}

bool pageread_init(pageread *driver, const pageread_config *config) {
    if (driver == NULL || config == NULL || !pageread_config_valid(config)) {
        return false;
    }
    memset(driver, 0, sizeof *driver);
    driver->config = *config;
    if (driver->config.limit_ms == 0u) {
        driver->config.limit_ms = PAGEREAD_LIMIT_MS;
    }
    memcpy(driver->socket_path, config->socket_path.ptr, config->socket_path.len);
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held, .capacity = sizeof driver->held};
    driver->number = core_at_most_u32(config->mono.ops->now_ms(config->mono.ctx) % UINT32_MAX, UINT32_MAX);
    driver->ready = pageread_line_init(driver);
    return driver->ready;
}

static void pageread_keep(pageread *driver, const evhost_delivery *delivery) {
    uint32_t len = delivery->head.len;
    uint64_t request_num = 0u;
    if (delivery->payload != NULL && len >= sizeof request_num) {
        memcpy(&request_num, delivery->payload, sizeof request_num);
    }
    if (delivery->again || driver->waiting_count >= PAGEREAD_WAITING_MOST) {
        pageread_refuse(driver, request_num, PAGEREAD_SILENT);
        return;
    }
    if (delivery->payload == NULL || len < PAGEREAD_WANTED_BYTES || len > PAGEREAD_WANTED_MOST) {
        pageread_refuse(driver, request_num, PAGEREAD_BAD_REQUEST);
        return;
    }
    uint32_t slot = (driver->waiting_first + driver->waiting_count) % PAGEREAD_WAITING_MOST;
    driver->waiting[slot].len = len;
    memcpy(driver->waiting[slot].bytes, delivery->payload, len);
    driver->waiting_count++;
}

static void pageread_take_wanted(pageread *driver, const evhost_delivery *delivery) {
    evhost_delivery question = *delivery;
    if (driver->config.fill == NULL || driver->config.fill->fill == NULL) {
        pageread_keep(driver, delivery);
        return;
    }
    driver->config.fill->fill(driver->config.fill_context, delivery, &driver->filled);
    question.payload = driver->filled.bytes;
    question.head.len = driver->filled.len;
    pageread_keep(driver, &question);
    memset(&driver->filled, 0, sizeof driver->filled);
}

static bool pageread_take(void *self, const evhost_delivery *delivery) {
    pageread *driver = self;
    if (driver == NULL || !driver->ready || delivery == NULL) {
        return false;
    }
    if (delivery->system != driver->config.kinds.system) {
        return true;
    }
    if (delivery->head.kind == driver->config.kinds.wanted_kind) {
        pageread_take_wanted(driver, delivery);
    } else if (delivery->head.kind == driver->config.kinds.cancel_kind && !delivery->again) {
        pageread_drop_all(driver);
    }
    return true;
}

static uint32_t pageread_idle_ms(const void *self) {
    const pageread *driver = self;
    if (driver->stage != PAGEREAD_STAGE_NONE) {
        return PAGEREAD_WAIT_MS;
    }
    return driver->waiting_count > 0u || driver->pending_count > 0u ? 0u : PAGEREAD_IDLE_MS;
}

static void pageread_turn(void *self, const drv_turn *turn) {
    pageread *driver = self;
    (void)turn;
    if (driver == NULL || !driver->ready) {
        return;
    }
    pageread_flush(driver);
    if (!drv_inlet_holding(&driver->inlet)) {
        pageread_turn_line(driver);
    }
}

static bool pageread_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops pageread_ops = {.take = pageread_take, .idle_ms = pageread_idle_ms,
                                     .turn = pageread_turn, .busy = pageread_busy};

drv pageread_driver(pageread *driver) {
    return (drv){.self = driver, .ops = &pageread_ops, .inlet = &driver->inlet};
}

bool pageread_asking(const pageread *driver) {
    return driver != NULL && driver->ready && (driver->stage != PAGEREAD_STAGE_NONE || driver->waiting_count > 0u);
}

pageread_counts pageread_get_counts(const pageread *driver) {
    pageread_counts none = {0u, 0u};
    return driver != NULL ? driver->counts : none;
}
