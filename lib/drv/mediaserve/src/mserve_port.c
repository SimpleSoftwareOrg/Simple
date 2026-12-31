#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { DISCARDS = 16 };

static bool kinds_sound(const mserve_kinds *kinds) {
    const uint16_t all[] = {kinds->asked_kind,   kinds->sent_kind,     kinds->answer_kind, kinds->serve_kind,
                            kinds->revoked_kind, kinds->finished_kind, kinds->sweep_kind};
    const uint32_t count = sizeof all / sizeof all[0];
    if (kinds->system >= EV_MAX_SYSTEMS) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (all[index] <= EV_KIND_STARTED || all[index] == EVHOST_NONE) return false;
        for (uint32_t other = 0; other < index; other++) {
            if (all[other] == all[index]) return false;
        }
    }
    return true;
}

static bool ports_sound(const mserve_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) return false;
    return config->wall.ops != NULL && config->wall.ops->now_utc != NULL;
}

static bool texts_sound(const mserve_config *config) {
    if (config->page.bytes == NULL || config->page.len == 0) return false;
    return config->script.bytes != NULL && config->script.len > 0;
}

static bool stores_sound(const mserve_config *config) {
    if (config->media == NULL || config->exports == NULL) return false;
    return !config->uploads || config->fate.look != NULL;
}

static bool config_sound(const mserve_config *config) {
    if (config->host == NULL || config->listener == NULL || config->keys_ops == NULL || config->keys_ops->keys == NULL) return false;
    if (config->site.origin.ptr == NULL || config->site.origin.len == 0) return false;
    return stores_sound(config) && texts_sound(config) && ports_sound(config) && kinds_sound(&config->kinds);
}

bool mserve_init(mserve *driver, const mserve_config *config) {
    if (driver == NULL) return false;
    memset(driver, 0, sizeof *driver);
    if (config == NULL || !config_sound(config)) return false;
    driver->config = *config;
    return true;
}

bool mserve_listen(mserve *driver, uint16_t *port) {
    if (driver == NULL || port == NULL || driver->config.host == NULL) return false;
    return plis_listen(driver->config.listener, port) == PLIS_OK;
}

typedef enum { HEARD_NOTHING = 0, HEARD_BYTES, HEARD_END } mserve_heard;

static mserve_heard discard(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    mserve_heard heard = HEARD_BYTES;
    for (uint32_t round = 0; round < DISCARDS && heard == HEARD_BYTES; round++) {
        size_t got = 0;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head, sizeof slot->head}, &got);
        if (received == PLIS_AGAIN) heard = HEARD_NOTHING;
        if (received != PLIS_AGAIN && (received != PLIS_OK || got == 0)) heard = HEARD_END;
    }
    return heard;
}

static bool late(const mserve *driver, uint32_t index) {
    return mserve_now(driver) >= driver->slots[index].deadline_ms;
}

static void wait_for_answer(mserve *driver, uint32_t index) {
    const mserve_slot *slot = &driver->slots[index];
    bool ended = !late(driver, index) && discard(driver, index) == HEARD_END;
    if (!ended && !late(driver, index)) return;
    if (!slot->pushed) mserve_upload_unasked(driver, slot->conn);
    if (ended) {
        mserve_close(driver, index);
    } else {
        mserve_refuse(driver, index, MEDIA_STATUS_TRY_AGAIN);
    }
}

static void receive(mserve *driver, uint32_t index) {
    if (late(driver, index) || mserve_now(driver) >= driver->slots[index].until_ms) {
        mserve_close(driver, index);
    } else {
        mserve_body_read(driver, index);
    }
}

static void drain(mserve *driver, uint32_t index) {
    if (late(driver, index) || discard(driver, index) == HEARD_END) mserve_close(driver, index);
}

static void send_on(mserve *driver, uint32_t index) {
    const mserve_stream *stream = &driver->slots[index].stream;
    if (stream->held && !mbook_permit_live(&driver->permits, stream->permit, stream->grant)) {
        mserve_close(driver, index);
        return;
    }
    mserve_send(driver, index);
}

void mserve_service(mserve *driver, uint32_t index) {
    mserve_phase phase = driver->slots[index].phase;
    if (phase == MSERVE_READING) {
        if (late(driver, index)) {
            mserve_close(driver, index);
        } else if (!driver->shut || !mserve_is_fresh(&driver->slots[index])) {
            mserve_read(driver, index);
        }
    }
    if (phase == MSERVE_RECEIVING) receive(driver, index);
    if (phase == MSERVE_ASKING) wait_for_answer(driver, index);
    if (phase == MSERVE_SENDING) send_on(driver, index);
    if (phase == MSERVE_DRAINING) drain(driver, index);
}

static uint32_t idle_for(const void *self) {
    const mserve *driver = self;
    bool active = false;
    if (driver == NULL || driver->config.host == NULL) return UINT32_MAX;
    if (mserve_storing(driver)) return 0;
    active = mbook_upload_at(&driver->uploads, MBOOK_STAGE_TELLING) != MBOOK_NONE;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        const mserve_slot *slot = &driver->slots[index];
        if (slot->phase == MSERVE_SENDING && !slot->blocked) return 0;
        active = active || slot->phase != MSERVE_FREE;
    }
    return active ? MSERVE_POLL_MS : MSERVE_LISTEN_MS;
}

static bool never_busy(const void *self) {
    (void)self;
    return false;
}

static void charge(mserve *driver, uint32_t away_ms) {
    uint32_t lost = away_ms > MSERVE_LISTEN_MS ? away_ms - MSERVE_LISTEN_MS : 0;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        mserve_slot *slot = &driver->slots[index];
        if (slot->phase != MSERVE_FREE) slot->deadline_ms = mserve_later(slot->deadline_ms, lost);
    }
}

static void finish_turn(mserve *driver, const drv_turn *turn) {
    if (!turn->indoors && driver->tidy_due) {
        driver->tidy_due = false;
        mserve_tidy_begin(driver);
    }
    if (!turn->indoors) mserve_store_turn(driver);
    if (!turn->low_space) mserve_push_waiting(driver, turn->accept);
}

static void turn_driver(void *self, const drv_turn *turn) {
    mserve *driver = self;
    if (driver == NULL || turn == NULL || driver->config.host == NULL) return;
    driver->list_failed = false;
    if (turn->starts != driver->starts) mserve_restart(driver, turn->starts);
    driver->shut = turn->shut;
    mserve_flights_clear(driver);
    charge(driver, turn->away_ms);
    mbook_permits_age(&driver->permits, mserve_now(driver));
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) mserve_service(driver, index);
    if (!driver->shut) mserve_accept(driver);
    finish_turn(driver, turn);
}

static const drv_ops mserve_ops = {.take = mserve_take, .idle_ms = idle_for, .turn = turn_driver,
                                   .busy = never_busy, .rests = mserve_rests, .calm = mserve_rests};

drv mserve_driver(mserve *driver) {
    return (drv){.self = driver, .ops = &mserve_ops};
}
