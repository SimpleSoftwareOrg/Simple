#include <string.h>

#include "lib/drv/uistream/src/uistream_internal.h"

static bool kinds_sound(const uistream_kinds *kinds) {
    if (kinds->system >= EV_MAX_SYSTEMS || kinds->opened <= EV_KIND_STARTED) return false;
    if (kinds->action <= EV_KIND_STARTED || kinds->closed <= EV_KIND_STARTED) return false;
    return kinds->opened != kinds->action && kinds->opened != kinds->closed && kinds->action != kinds->closed;
}

static bool viewer_sound(const uistream_config *config) {
    const uistream_kinds *kinds = &config->kinds;
    if (config->viewer.person == NULL) return true;
    if (kinds->viewer <= EV_KIND_STARTED || kinds->viewer == kinds->opened) return false;
    return kinds->viewer != kinds->action && kinds->viewer != kinds->closed;
}

static bool parts_present(const uistream_config *config) {
    if (config == NULL || config->host == NULL || config->sys == NULL) return false;
    return config->path != NULL && config->selector != NULL;
}

static bool ports_present(const uistream_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    return config->screens.ops != NULL && config->screens.ops->ask != NULL;
}

bool uistream_init(uistream *stream, const uistream_config *config) {
    punix_slots_t slots;
    if (stream == NULL || !parts_present(config) || !ports_present(config) || !kinds_sound(&config->kinds)) return false;
    if (!viewer_sound(config)) return false;
    memset(stream, 0, sizeof *stream);
    stream->config = *config;
    stream->selector = EVHOST_NONE;
    stream->inlet = (drv_inlet){.host = config->host, .bytes = stream->held, .capacity = UISTREAM_EVENT_BYTES};
    slots = (punix_slots_t){.fds = stream->fds, .wait_fds = stream->wait_fds, .count = UI_MAX_CONN};
    if (!punix_init(&stream->listener, config->sys, config->sys_ctx, slots)) return false;
    return punix_listen(&stream->listener, config->path, config->mode) == PUNIX_OK;
}

void uistream_ask_screens(uistream *stream, uistream_ask *ask) {
    const uistream_screens *screens = &stream->config.screens;
    screens->ops->ask(screens->context, ask);
}

static evhost_input input_of(const uistream *stream, uint16_t kind, uint32_t len) {
    return (evhost_input){.system = stream->config.kinds.system, .kind = kind, .len = len, .payload = stream->event};
}

drv_push_rc uistream_push(uistream *stream, uint16_t kind, uint32_t len) {
    const evhost_input input = input_of(stream, kind, len);
    return drv_inlet_push(&stream->inlet, &input);
}

void uistream_give(uistream *stream, uint16_t kind, uint32_t len) {
    const evhost_input input = input_of(stream, kind, len);
    drv_inlet_give(&stream->inlet, &input);
}

static bool live_due(uistream *stream) {
    const uistream_watch *watch = &stream->config.watch;
    if (watch->moved != NULL && watch->moved(watch->context)) stream->live = true;
    return stream->live && stream->now_ms - stream->drawn_ms >= UISTREAM_LIVE_MS;
}

static void refresh(uistream *stream) {
    evhost *host = stream->config.host;
    uint16_t system = stream->config.kinds.system;
    uint64_t synced = evhost_synced_end(host);
    uistream_ask ask = {.verb = UISTREAM_REFRESH};
    bool live = live_due(stream);
    if (stream->drawn && synced == stream->synced && !live) return;
    if (stream->selector == EVHOST_NONE) stream->selector = evhost_selector(host, system, stream->config.selector);
    if (stream->selector != EVHOST_NONE) ask.state = evhost_state(host, system, stream->selector, &ask.bytes);
    if (ask.state == NULL) ask.bytes = 0u;
    stream->synced = synced;
    stream->drawn = true;
    stream->drawn_ms = stream->now_ms;
    stream->live = false;
    uistream_ask_screens(stream, &ask);
}

static void charge(uistream *stream, uint32_t away_ms) {
    uint32_t lost = away_ms > UISTREAM_POLL_MS ? away_ms - UISTREAM_POLL_MS : 0u;
    for (uint32_t slot = 0; slot < UI_MAX_CONN; slot++) {
        stream->slots[slot].drain_ms += lost;
        stream->slots[slot].stale_ms += lost;
    }
}

static void serve(uistream *stream, uint32_t slot, bool low_space) {
    if (!evhost_is_open(stream->config.host) || stream->slots[slot].phase != UISTREAM_OPEN) return;
    if (!uistream_same_viewer(stream, slot)) return;
    if (!low_space) uistream_read(stream, slot);
    if (stream->slots[slot].phase == UISTREAM_OPEN) uistream_fill(stream, slot);
    if (stream->slots[slot].phase == UISTREAM_OPEN) uistream_flush(stream, slot);
    if (stream->slots[slot].phase == UISTREAM_OPEN) uistream_check(stream, slot);
}

static void stream_turn(void *self, const drv_turn *turn) {
    uistream *stream = self;
    if (stream == NULL || turn == NULL || !evhost_is_open(stream->config.host)) return;
    stream->now_ms = stream->config.mono.ops->now_ms(stream->config.mono.ctx);
    if (drv_inlet_retry(&stream->inlet) == DRV_STOPPED) return;
    uistream_reopened(stream, turn->starts);
    charge(stream, turn->away_ms);
    uistream_notices(stream);
    refresh(stream);
    for (uint32_t slot = 0; slot < UI_MAX_CONN; slot++) serve(stream, slot, turn->low_space);
    if (turn->accept && !turn->low_space) uistream_accept(stream);
}

static bool stream_take(void *self, const evhost_delivery *delivery) {
    (void)self;
    (void)delivery;
    return true;
}

static uint32_t stream_idle(const void *self) {
    (void)self;
    return UISTREAM_POLL_MS;
}

static bool stream_busy(const void *self) {
    (void)self;
    return false;
}

static const drv_ops uistream_ops = {.take = stream_take, .idle_ms = stream_idle,
                                     .turn = stream_turn, .busy = stream_busy};

drv uistream_driver(uistream *stream) {
    return (drv){.self = stream, .ops = &uistream_ops};
}

const drv_inlet *uistream_inlet(const uistream *stream) {
    return stream == NULL ? NULL : &stream->inlet;
}

const uistream_slot *uistream_slot_of(const uistream *stream, uint32_t slot) {
    return stream == NULL || slot >= UI_MAX_CONN ? NULL : &stream->slots[slot];
}
