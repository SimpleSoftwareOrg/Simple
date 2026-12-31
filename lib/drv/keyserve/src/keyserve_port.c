#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/drv/keyserve/src/keyserve_internal.h"

enum { KEYSERVE_VISIBLE_LOW = 0x21, KEYSERVE_VISIBLE_HIGH = 0x7E };

static const char KEYSERVE_SCHEME[] = "https://";
static const char KEYSERVE_PATH[] = "/keys";

static bool keyserve_ports_sound(const keyserve_config *config) {
    if (config->host == NULL || config->listener == NULL || config->store == NULL) return false;
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    if (config->random.ops == NULL || config->random.ops->fill == NULL) return false;
    return config->wall.ops != NULL && config->wall.ops->now_utc != NULL;
}

static bool keyserve_asks_sound(const keyserve_config *config) {
    const keyserve_asks_ops *ops = config->asks.ops;
    return ops != NULL && ops->owner != NULL && ops->known != NULL && ops->page != NULL && config->signin.keys != NULL;
}

static bool keyserve_kind_sound(uint16_t kind) {
    return kind > EV_KIND_STARTED && kind != EVHOST_NONE;
}

static bool keyserve_events_sound(const keyserve_events *events) {
    const keyserve_events_ops *ops = events->ops;
    if (events->system >= EV_MAX_SYSTEMS || ops == NULL || ops->changed == NULL || ops->page == NULL) return false;
    if (ops->valid == NULL) return false;
    return keyserve_kind_sound(events->changed_kind) && keyserve_kind_sound(events->page_kind) &&
           events->changed_kind != events->page_kind;
}

static bool keyserve_text_sound(const keyserve_text *text) {
    return text->bytes != NULL && text->len > 0;
}

static bool keyserve_host_sound(core_str_t origin) {
    for (size_t index = sizeof KEYSERVE_SCHEME - 1u; index < origin.len; index++) {
        unsigned char code = (unsigned char)origin.ptr[index];
        if (code < KEYSERVE_VISIBLE_LOW || code > KEYSERVE_VISIBLE_HIGH || code == '/') return false;
    }
    return true;
}

static bool keyserve_site_sound(const webhead_site *site) {
    core_str_t origin = site->origin;
    if (!core_str_starts_with(origin, core_str_from_cstr(KEYSERVE_SCHEME)) || origin.len < sizeof KEYSERVE_SCHEME) return false;
    if (origin.len + sizeof KEYSERVE_PATH - 1u > KEYSERVE_ADDRESS_BYTES || !edgetoken_config_ok(&site->token)) return false;
    return keyserve_host_sound(origin);
}

static bool keyserve_config_sound(const keyserve_config *config) {
    if (!keyserve_ports_sound(config) || !keyserve_asks_sound(config) || !keyserve_events_sound(&config->events)) return false;
    if (config->rule_count == 0 || !keybook_rules_ok(config->rules, config->rule_count)) return false;
    if (!keyserve_text_sound(&config->page) || !keyserve_text_sound(&config->script)) return false;
    return keyserve_text_sound(&config->style) && keyserve_site_sound(&config->signin.site);
}

static bool keyserve_draw_run(keyserve *driver) {
    static const uint8_t nothing[KEYSERVE_RUN_BYTES] = {0};
    const ports_random_t *random = &driver->config.random;
    uint8_t drawn[KEYSERVE_RUN_BYTES] = {0};
    if (random->ops->fill(random->ctx, drawn, sizeof drawn) != PORTS_RANDOM_OK) return false;
    core_hex_write(driver->run, drawn, sizeof drawn);
    return memcmp(drawn, nothing, sizeof drawn) != 0;
}

bool keyserve_init(keyserve *driver, const keyserve_config *config) {
    core_str_t origin;
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (config == NULL || !keyserve_config_sound(config)) return false;
    driver->config = *config;
    if (!keyserve_draw_run(driver)) {
        memset(driver, 0, sizeof *driver);
        return false;
    }
    origin = config->signin.site.origin;
    memcpy(driver->address, origin.ptr, origin.len);
    memcpy(driver->address + origin.len, KEYSERVE_PATH, sizeof KEYSERVE_PATH - 1u);
    driver->address_len = origin.len + sizeof KEYSERVE_PATH - 1u;
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held, .capacity = sizeof driver->held};
    return true;
}

bool keyserve_listen(keyserve *driver, uint16_t *port) {
    if (driver == NULL || port == NULL || driver->config.host == NULL) return false;
    return plis_listen(driver->config.listener, port) == PLIS_OK;
}

bool keyserve_wall(const keyserve *driver, int64_t *seconds) {
    ports_wall_time_t now = {0, 0};
    if (driver->config.wall.ops->now_utc(driver->config.wall.ctx, &now) != PORTS_WALL_OK || now.sec < 1) return false;
    *seconds = now.sec;
    return true;
}

bool keyserve_ready(const keyserve *driver) {
    if (!driver->opening.settled || driver->low_space || drv_inlet_holding(&driver->inlet)) return false;
    return evhost_is_open(driver->config.host);
}

static uint32_t keyserve_idle(const void *self) {
    const keyserve *driver = self;
    bool active;
    if (driver == NULL || driver->config.host == NULL) return UINT32_MAX;
    active = !driver->opening.settled || drv_inlet_holding(&driver->inlet);
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        const keyserve_slot *slot = &driver->slots[index];
        if (slot->phase == KEYSERVE_SENDING && !slot->blocked) return 0;
        active = active || slot->phase != KEYSERVE_FREE;
    }
    return active ? KEYSERVE_POLL_MS : KEYSERVE_LISTEN_MS;
}

static bool keyserve_never_busy(const void *self) {
    (void)self;
    return false;
}

static bool keyserve_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static void keyserve_charge(keyserve *driver, uint32_t away_ms) {
    uint32_t lost = away_ms > KEYSERVE_LISTEN_MS ? away_ms - KEYSERVE_LISTEN_MS : 0;
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        keyserve_slot *slot = &driver->slots[index];
        if (slot->phase != KEYSERVE_FREE) slot->deadline_ms = keyserve_later(slot->deadline_ms, lost);
    }
}

static void keyserve_turn(void *self, const drv_turn *turn) {
    keyserve *driver = self;
    if (driver == NULL || turn == NULL || driver->config.host == NULL) return;
    if (turn->starts != driver->starts) keyserve_restart(driver, turn->starts);
    if (driver->starts == 0) return;
    if (drv_inlet_retry(&driver->inlet) == DRV_STOPPED) {
        keyserve_close_all(driver);
        return;
    }
    driver->low_space = turn->low_space;
    driver->shut = turn->shut;
    keyserve_charge(driver, turn->away_ms);
    keyserve_open_step(driver);
    for (uint32_t index = 0; index < KEYSERVE_CONNECTIONS; index++) keyserve_service(driver, index);
    if (!driver->shut) keyserve_accept(driver);
}

static const drv_ops keyserve_ops = {.take = keyserve_take, .idle_ms = keyserve_idle,
                                     .turn = keyserve_turn, .busy = keyserve_never_busy,
                                     .rests = keyserve_rests, .calm = keyserve_calm};

drv keyserve_driver(keyserve *driver) {
    return (drv){.self = driver, .ops = &keyserve_ops, .inlet = driver == NULL ? NULL : &driver->inlet};
}
