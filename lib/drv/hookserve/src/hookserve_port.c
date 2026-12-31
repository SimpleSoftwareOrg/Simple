#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/hookserve/src/hookserve_internal.h"

static bool hookserve_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len < 1) return false;
    return name.len <= SECRETS_NAME_MAX;
}

static bool hookserve_ports_ok(const hookserve_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    return config->wall.ops != NULL && config->wall.ops->now_utc != NULL;
}

static bool hookserve_kinds_ok(const hookserve_config *config) {
    if (config->system >= EV_MAX_SYSTEMS) return false;
    if (config->received_kind <= EV_KIND_STARTED || config->received_kind == EVHOST_NONE) return false;
    if (config->blob_kind <= EV_KIND_STARTED || config->blob_kind == EVHOST_NONE) return false;
    return config->received_kind != config->blob_kind;
}

static bool hookserve_names_ok(const hookserve_config *config) {
    if (!hookserve_name_ok(config->page_secret_name) || !hookserve_name_ok(config->page_token_name)) return false;
    if (!hookserve_name_ok(config->instagram_secret_name)) return false;
    return hookserve_name_ok(config->instagram_token_name);
}

static bool hookserve_config_ok(const hookserve_config *config) {
    if (config->host == NULL || config->listener == NULL) return false;
    if (config->secret_store == NULL || config->blob_store == NULL) return false;
    if (!hooks_config_ok(&config->hooks)) return false;
    return hookserve_ports_ok(config) && hookserve_kinds_ok(config) && hookserve_names_ok(config);
}

bool hookserve_init(hookserve *driver, const hookserve_config *config) {
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (config == NULL || !hookserve_config_ok(config)) return false;
    driver->config = *config;
    return true;
}

bool hookserve_listen(hookserve *driver, uint16_t *port) {
    if (driver == NULL || port == NULL || driver->config.host == NULL) return false;
    return plis_listen(driver->config.listener, port) == PLIS_OK;
}

static uint32_t hookserve_idle_for(const void *self) {
    const hookserve *driver = self;
    bool active = false;
    if (driver == NULL || driver->config.host == NULL) return UINT32_MAX;
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        const hookserve_slot_t *slot = &driver->slots[index];
        if (slot->phase == HOOKSERVE_PHASE_SENDING && !slot->blocked) return 0;
        active = active || slot->phase != HOOKSERVE_PHASE_FREE;
    }
    return active ? HOOKSERVE_POLL_MS : HOOKSERVE_LISTEN_MS;
}

static bool hookserve_never_busy(const void *self) {
    (void)self;
    return false;
}

static void hookserve_charge(hookserve *driver, uint32_t away_ms) {
    uint32_t lost = away_ms > HOOKSERVE_LISTEN_MS ? away_ms - HOOKSERVE_LISTEN_MS : 0;
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) {
        hookserve_slot_t *slot = &driver->slots[index];
        if (slot->phase != HOOKSERVE_PHASE_FREE) slot->deadline_ms = hookserve_later(slot->deadline_ms, lost);
    }
}

static void hookserve_turn_driver(void *self, const drv_turn *turn) {
    hookserve *driver = self;
    if (driver == NULL || turn == NULL || driver->config.host == NULL) return;
    if (turn->starts != driver->starts) hookserve_restart(driver, turn->starts);
    driver->shut = turn->shut;
    hookserve_charge(driver, turn->away_ms);
    for (uint32_t index = 0; index < HOOKSERVE_CONNECTIONS; index++) hookserve_service(driver, index);
    if (!driver->shut) hookserve_accept(driver);
}

static bool hookserve_take(void *self, const evhost_delivery *delivery) {
    if (self == NULL || delivery == NULL) return true;
    return true;
}

static const drv_ops hookserve_ops = {.take = hookserve_take, .idle_ms = hookserve_idle_for,
                                      .turn = hookserve_turn_driver, .busy = hookserve_never_busy,
                                      .rests = hookserve_rests, .calm = hookserve_calm};

drv hookserve_driver(hookserve *driver) {
    return (drv){.self = driver, .ops = &hookserve_ops};
}
