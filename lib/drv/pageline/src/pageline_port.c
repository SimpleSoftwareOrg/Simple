#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/pageline/src/pageline_internal.h"

static bool pageline_ports_sound(const pageline_config *config) {
    if (config->host == NULL || config->listener == NULL) return false;
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    if (config->wall.ops == NULL || config->wall.ops->now_utc == NULL) return false;
    return config->max_lines <= PAGELINE_LINES;
}

static bool pageline_asks_sound(const pageline_asks *asks) {
    return asks->ops != NULL && asks->ops->person != NULL && asks->ops->mark != NULL && asks->ops->state != NULL;
}

static bool pageline_signin_sound(const pageline_signin *signin) {
    const core_str_t *viewer = signin->site.viewer;
    if (viewer != NULL && (viewer->ptr == NULL || viewer->len == 0 || viewer->len >= EDGETOKEN_CLIENT_ID_BYTES)) return false;
    if (signin->keys == NULL || !edgetoken_config_ok(&signin->site.token)) return false;
    return pageline_origin_sound(signin->site.origin);
}

static bool pageline_config_sound(const pageline_config *config) {
    return pageline_ports_sound(config) && pageline_asks_sound(&config->asks) && pageline_signin_sound(&config->signin);
}

bool pageline_init(pageline *driver, const pageline_config *config) {
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (config == NULL || !pageline_config_sound(config)) return false;
    driver->config = *config;
    driver->max_lines = config->max_lines == 0 ? PAGELINE_LINES : config->max_lines;
    driver->head_owner = PAGELINE_LINES;
    return true;
}

bool pageline_listen(pageline *driver, uint16_t *port) {
    plis_t *listener;
    if (driver == NULL || port == NULL || driver->config.host == NULL) return false;
    listener = driver->config.listener;
    if (plis_set_limits(listener, PAGELINE_LINES, PAGELINE_BACKLOG) != PLIS_OK) return false;
    driver->stopping = false;
    driver->listening = plis_listen(listener, port) == PLIS_OK;
    return driver->listening;
}

void pageline_stop(pageline *driver) {
    uint64_t now_ms;
    if (driver == NULL || !driver->listening || driver->stopping) return;
    now_ms = pageline_now(driver);
    driver->stopping = true;
    driver->stop_deadline_ms = pageline_later(now_ms, PAGELINE_STOP_MS);
    pageline_close_all_stop(driver, now_ms);
}

bool pageline_stopped(const pageline *driver) {
    if (driver == NULL) return true;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (driver->slots[index].phase != PAGELINE_FREE) return false;
    }
    return !driver->listening || driver->stopping;
}

static bool pageline_any_active(const pageline *driver) {
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (driver->slots[index].phase != PAGELINE_FREE) return true;
    }
    return false;
}

static bool pageline_slot_urgent(const pageline_slot *slot) {
    if (slot->phase == PAGELINE_FREE) return false;
    if (slot->out_sent < slot->out_len && !slot->send_blocked) return true;
    if (slot->ctrl_sent < slot->ctrl_len && !slot->ctrl_blocked) return true;
    return slot->read_more && (slot->phase == PAGELINE_WAIT_GREETING || slot->phase == PAGELINE_OPEN) && !slot->record.over_queued;
}

static bool pageline_any_urgent(const pageline *driver) {
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        if (pageline_slot_urgent(&driver->slots[index])) return true;
    }
    return pageline_scan_pending(driver);
}

uint32_t pageline_idle(const void *self) {
    const pageline *driver = self;
    if (driver == NULL || !driver->listening) return UINT32_MAX;
    return pageline_any_urgent(driver) ? 0 : PAGELINE_IDLE_MS;
}

static bool pageline_never_busy(const void *self) {
    (void)self;
    return false;
}

static bool pageline_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static void pageline_charge(pageline *driver, uint32_t away_ms) {
    uint32_t lost = away_ms > PAGELINE_IDLE_MS ? away_ms - PAGELINE_IDLE_MS : 0;
    if (lost == 0) return;
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        pageline_slot *slot = &driver->slots[index];
        if (slot->phase == PAGELINE_FREE) continue;
        if (slot->phase == PAGELINE_WAIT_HEAD || slot->phase == PAGELINE_HEAD) {
            slot->head_deadline_ms = pageline_later(slot->head_deadline_ms, lost);
        } else if (slot->phase == PAGELINE_WAIT_GREETING) {
            slot->greeting_deadline_ms = pageline_later(slot->greeting_deadline_ms, lost);
        }
        if (pageline_send_pending(slot)) slot->send_stall_ms = pageline_later(slot->send_stall_ms, lost);
    }
}

static void pageline_handle_restart(pageline *driver, uint64_t starts, uint64_t now_ms) {
    if (driver->starts != 0) pageline_close_all_stop(driver, now_ms);
    driver->starts = starts;
}

static void pageline_finish_stop(pageline *driver) {
    if (!driver->stopping || pageline_any_active(driver)) return;
    driver->listening = false;
}

void pageline_turn(void *self, const drv_turn *turn) {
    pageline *driver = self;
    pageline_moment moment = {0, 0, false, {0}};
    if (driver == NULL || turn == NULL || !driver->listening) return;
    moment.mono_ms = pageline_now(driver);
    if (turn->starts != driver->starts) pageline_handle_restart(driver, turn->starts, moment.mono_ms);
    if (driver->starts == 0) return;
    pageline_charge(driver, turn->away_ms);
    moment.wall_known = pageline_wall(driver, &moment.now_utc);
    if (!driver->stopping) pageline_poll_states(driver, moment.mono_ms);
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) pageline_service(driver, index, &moment);
    if (!driver->stopping) pageline_accept(driver);
    pageline_finish_stop(driver);
}

static const drv_ops pageline_ops = {.take = pageline_take, .idle_ms = pageline_idle,
                                     .turn = pageline_turn, .busy = pageline_never_busy};

drv pageline_driver(pageline *driver) {
    return (drv){.self = driver, .ops = &pageline_ops, .inlet = NULL};
}
