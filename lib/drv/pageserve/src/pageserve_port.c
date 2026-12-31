#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageserve/src/pageserve_internal.h"

enum { PAGESERVE_VISIBLE_LOW = 0x21, PAGESERVE_VISIBLE_HIGH = 0x7E, PAGESERVE_ORIGIN_BYTES = 256, PAGESERVE_OFFSET_MOST_S = 50400 };

static const char PAGESERVE_SCHEME[] = "https://";

static bool pageserve_ports_sound(const pageserve_config *config) {
    if (config->host == NULL || config->listener == NULL) return false;
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    if (config->sink.ops == NULL || config->sink.ops->say == NULL) return false;
    if (config->base_offset_s < -PAGESERVE_OFFSET_MOST_S || config->base_offset_s > PAGESERVE_OFFSET_MOST_S) return false;
    return config->wall.ops != NULL && config->wall.ops->now_utc != NULL;
}

static bool pageserve_asks_sound(const pageserve_asks *asks) {
    const pageserve_asks_ops *ops = asks->ops;
    if (ops == NULL || ops->person == NULL || ops->begin == NULL || ops->step == NULL) return false;
    if (asks->places > PAGESERVE_CONNECTIONS || (ops->turn_to == NULL ? asks->places > 1 : asks->places == 0)) return false;
    return ops->drop != NULL && ops->page_name != NULL;
}

core_str_t pageserve_host_of(core_str_t origin) {
    return (core_str_t){.ptr = origin.ptr + sizeof PAGESERVE_SCHEME - 1u, .len = origin.len - (sizeof PAGESERVE_SCHEME - 1u)};
}

static bool pageserve_host_sound(core_str_t origin) {
    for (size_t index = sizeof PAGESERVE_SCHEME - 1u; index < origin.len; index++) {
        unsigned char code = (unsigned char)origin.ptr[index];
        if (code < PAGESERVE_VISIBLE_LOW || code > PAGESERVE_VISIBLE_HIGH || code == '/') return false;
    }
    return true;
}

static bool pageserve_signin_sound(const pageserve_signin *signin) {
    core_str_t origin = signin->site.origin;
    const core_str_t *viewer = signin->site.viewer;
    if (viewer != NULL && (viewer->ptr == NULL || viewer->len == 0 || viewer->len > PAGESERVE_VIEWER_NAME_BYTES)) return false;
    if (signin->keys == NULL || !edgetoken_config_ok(&signin->site.token)) return false;
    if (!core_str_starts_with(origin, core_str_from_cstr(PAGESERVE_SCHEME))) return false;
    if (origin.len < sizeof PAGESERVE_SCHEME || origin.len > PAGESERVE_ORIGIN_BYTES) return false;
    return pageserve_host_sound(origin);
}

static bool pageserve_config_sound(const pageserve_config *config) {
    if (!pageserve_ports_sound(config) || !pageserve_asks_sound(&config->asks)) return false;
    if (!pageserve_presses_sound(&config->presses)) return false;
    if (config->shell.bytes == NULL || config->shell.len == 0) return false;
    return pageserve_signin_sound(&config->signin) && pageserve_files_sound(config);
}

bool pageserve_init(pageserve *driver, const pageserve_config *config) {
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (config == NULL || !pageserve_config_sound(config)) return false;
    driver->config = *config;
    if (pageserve_shell_write(driver)) return true;
    memset(driver, 0, sizeof *driver);
    return false;
}

bool pageserve_listen(pageserve *driver, uint16_t *port) {
    plis_t *listener;
    if (driver == NULL || port == NULL || driver->config.host == NULL) return false;
    listener = driver->config.listener;
    if (plis_set_limits(listener, PAGESERVE_CONNECTIONS, PAGESERVE_BACKLOG) != PLIS_OK) return false;
    driver->listening = plis_listen(listener, port) == PLIS_OK;
    return driver->listening;
}

bool pageserve_wall(const pageserve *driver, int64_t *seconds) {
    ports_wall_time_t now = {0, 0};
    if (driver->config.wall.ops->now_utc(driver->config.wall.ctx, &now) != PORTS_WALL_OK || now.sec < 1) return false;
    *seconds = now.sec;
    return true;
}

static bool pageserve_awake(const pageserve *driver) {
    uint64_t now;
    if (driver->ended_ms == 0) return false;
    now = pageserve_now(driver);
    return now >= driver->ended_ms && now - driver->ended_ms < PAGESERVE_AWAKE_MS;
}

static bool pageserve_sends(const pageserve *driver) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase == PAGESERVE_SENDING && !driver->slots[index].blocked) return true;
    }
    return false;
}

static bool pageserve_active(const pageserve *driver) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (driver->slots[index].phase != PAGESERVE_FREE) return true;
    }
    return false;
}

static uint32_t pageserve_idle(const void *self) {
    const pageserve *driver = self;
    if (driver == NULL || !driver->listening) return UINT32_MAX;
    if (pageserve_sends(driver) || pageserve_look_due(driver)) return 0;
    return pageserve_active(driver) || pageserve_awake(driver) ? PAGESERVE_POLL_MS : PAGESERVE_LISTEN_MS;
}

static bool pageserve_never_busy(const void *self) {
    (void)self;
    return false;
}

static bool pageserve_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static void pageserve_note_outside(pageserve *driver, uint32_t outside_ms) {
    driver->outside_ms = outside_ms;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        uint32_t *waited = &driver->slots[index].outside_ms;
        if (driver->slots[index].phase == PAGESERVE_FREE) continue;
        *waited = outside_ms > UINT32_MAX - *waited ? UINT32_MAX : *waited + outside_ms;
    }
}

static void pageserve_charge(pageserve *driver, uint32_t away_ms) {
    uint32_t lost = away_ms > PAGESERVE_LISTEN_MS ? away_ms - PAGESERVE_LISTEN_MS : 0;
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        pageserve_slot *slot = &driver->slots[index];
        if (slot->phase != PAGESERVE_FREE) slot->deadline_ms = pageserve_later(slot->deadline_ms, lost);
    }
}

static void pageserve_turn(void *self, const drv_turn *turn) {
    pageserve *driver = self;
    if (driver == NULL || turn == NULL || !driver->listening) return;
    if (turn->starts != driver->starts) pageserve_restart(driver, turn->starts);
    if (driver->starts == 0) return;
    driver->low_space = turn->low_space;
    driver->shut = turn->shut;
    pageserve_charge(driver, turn->away_ms);
    pageserve_note_outside(driver, turn->outside_ms);
    pageserve_tally_slow_minute(driver);
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) pageserve_service(driver, index);
    if (!driver->shut) pageserve_accept(driver);
    pageserve_look_work(driver);
}

static const drv_ops pageserve_ops = {.take = pageserve_take, .idle_ms = pageserve_idle,
                                      .turn = pageserve_turn, .busy = pageserve_never_busy,
                                      .rests = pageserve_rests, .calm = pageserve_calm};

drv pageserve_driver(pageserve *driver) {
    return (drv){.self = driver, .ops = &pageserve_ops, .inlet = NULL};
}
