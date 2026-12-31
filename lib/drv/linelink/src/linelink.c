#include <string.h>

#include "lib/drv/linelink/src/linelink_internal.h"

enum { LINELINK_KINDS = 5 };

static const char LINELINK_SELECTOR[] = "line.lines";

static bool kinds_valid(const linelink_kinds *kinds) {
    const uint16_t all[LINELINK_KINDS] = {kinds->opened, kinds->came, kinds->closed, kinds->taken, kinds->refused};
    if (kinds->system >= EV_MAX_SYSTEMS) return false;
    for (uint32_t index = 0; index < LINELINK_KINDS; index++) {
        if (all[index] < EV_SCOPE_KINDS) return false;
        for (uint32_t earlier = 0; earlier < index; earlier++) {
            if (all[earlier] == all[index]) return false;
        }
    }
    return true;
}

static bool config_valid(const linelink_config *config) {
    if (config == NULL || config->host == NULL || config->path == NULL) return false;
    if (config->clock.ops == NULL || config->clock.ops->now_ms == NULL) return false;
    return kinds_valid(&config->kinds);
}

bool linelink_init(linelink *link, const linelink_config *config) {
    punix_slots_t slots;
    if (link == NULL) return false;
    memset(link, 0, sizeof *link);
    if (!config_valid(config)) return false;
    link->config = *config;
    link->selector = EVHOST_NONE;
    link->inlet = (drv_inlet){.host = config->host, .bytes = link->held, .capacity = sizeof link->held};
    slots = (punix_slots_t){.fds = link->fds, .wait_fds = link->wait_fds, .count = LINELINK_SLOTS};
    if (!punix_init(&link->listener, config->sys, config->sys_ctx, slots)) return false;
    link->ready = punix_listen(&link->listener, config->path, LINELINK_MODE) == PUNIX_OK;
    return link->ready;
}

static bool link_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return false;
}

static bool look_up(linelink *link) {
    const evhost *host = link->config.host;
    uint32_t bytes = 0;
    if (link->selector == EVHOST_NONE) link->selector = evhost_selector(host, link->config.kinds.system, LINELINK_SELECTOR);
    if (link->selector == EVHOST_NONE) return false;
    link->book = evhost_state(host, link->config.kinds.system, link->selector, &bytes);
    link->synced = evhost_synced_end(host);
    return link->book != NULL && bytes == sizeof(linebook_state);
}

static uint64_t larger(uint64_t one, uint64_t other) {
    return one > other ? one : other;
}

static void catch_up(linelink *link) {
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) {
        linelink_place *place = &link->places[index];
        if (linelink_opening(link, index + 1u)) continue;
        place->heard = larger(place->heard, link->book->places[index].taken);
        place->told = larger(place->told, link->book->places[index].taken);
    }
}

static void pardon(linelink *link, uint64_t lost_ms) {
    for (uint32_t index = 0; index < LINELINK_SLOTS; index++) link->slots[index].moved_ms += lost_ms;
}

static void serve(linelink *link) {
    for (uint32_t index = 0; index < LINELINK_SLOTS; index++) {
        if (!punix_conn_open(&link->listener, index)) continue;
        linelink_read(link, index);
        if (link->slots[index].doom == 0) linelink_send(link, index);
        linelink_judge(link, index);
    }
}

static bool may_go_on(linelink *link, const drv_turn *turn) {
    uint64_t before_ms = link->now_ms;
    link->now_ms = link->config.clock.ops->now_ms(link->config.clock.ctx);
    if (drv_inlet_retry(&link->inlet) != DRV_PUSHED || turn->low_space) {
        pardon(link, link->now_ms - before_ms);
        return false;
    }
    if (turn->away_ms > LINELINK_POLL_MS) pardon(link, turn->away_ms - LINELINK_POLL_MS);
    return true;
}

static void link_turn(void *self, const drv_turn *turn) {
    linelink *link = self;
    if (link == NULL || turn == NULL || !link->ready || !evhost_is_open(link->config.host)) return;
    link->more = false;
    if (!may_go_on(link, turn)) return;
    if (!look_up(link)) return;
    catch_up(link);
    serve(link);
    linelink_tell(link);
    if (turn->accept) linelink_accept(link);
}

static uint32_t link_idle_ms(const void *self) {
    const linelink *link = self;
    if (link == NULL || !link->ready) return UINT32_MAX;
    if (link->more || drv_inlet_holding(&link->inlet) || link->synced != evhost_synced_end(link->config.host)) return 0;
    return LINELINK_POLL_MS;
}

static bool link_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops linelink_ops = {.take = link_take, .idle_ms = link_idle_ms,
                                     .turn = link_turn, .busy = link_busy};

drv linelink_driver(linelink *link) {
    return (drv){.self = link, .ops = &linelink_ops};
}
