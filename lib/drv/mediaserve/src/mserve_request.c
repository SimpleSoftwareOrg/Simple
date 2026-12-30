#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

static void route(mserve *driver, uint32_t index) {
    switch (driver->slots[index].request.path.route) {
    case MEDIA_ROUTE_PAGE:
        mserve_static(driver, index, MEDIA_ANSWER_PAGE);
        break;
    case MEDIA_ROUTE_SCRIPT:
        mserve_static(driver, index, MEDIA_ANSWER_SCRIPT);
        break;
    case MEDIA_ROUTE_ITEM:
    case MEDIA_ROUTE_EXPORT:
    case MEDIA_ROUTE_ORIGINAL:
        mserve_want_file(driver, index);
        break;
    default:
        mserve_upload_want(driver, index);
        break;
    }
}

static void admitted(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    core_str_t email = {.ptr = slot->request.email, .len = slot->request.email_len};
    bool known = mbook_email_set(&slot->email, email);
    bool sound = mserve_body_early(slot);
    memset(slot->head, 0, sizeof slot->head);
    slot->head_len = 0;
    if (!known || !sound) {
        mserve_refuse(driver, index, known ? MEDIA_STATUS_BAD_REQUEST : MEDIA_STATUS_FORBIDDEN);
        return;
    }
    if (mserve_crowded(driver, index)) {
        mserve_refuse(driver, index, MEDIA_STATUS_TRY_AGAIN);
        return;
    }
    route(driver, index);
}

static bool checked(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    const ports_wall_t *wall = &driver->config.wall;
    ports_wall_time_t now = {0, 0};
    media_head head = {.bytes = slot->head, .len = slot->head_len, .keys = driver->config.keys(driver->config.keys_context)};
    media_head_rc result;
    if (wall->ops->now_utc(wall->ctx, &now) != PORTS_WALL_OK) {
        mserve_refuse(driver, index, MEDIA_STATUS_TRY_AGAIN);
        return true;
    }
    head.now_utc = now.sec;
    result = media_head_check(&driver->config.site, &head, &driver->work, &slot->request);
    if (result == MEDIA_HEAD_NEED_MORE) return false;
    if (result == MEDIA_HEAD_ADMITTED) {
        admitted(driver, index);
    } else {
        mserve_refuse(driver, index, slot->request.status);
    }
    return true;
}

void mserve_read(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    while (slot->phase == MSERVE_READING) {
        size_t got = 0;
        size_t room = sizeof slot->head - slot->head_len;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->head + slot->head_len, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            mserve_close(driver, index);
            return;
        }
        slot->head_len += got;
        if (checked(driver, index)) return;
    }
}

void mserve_ask(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    slot->phase = MSERVE_ASKING;
    slot->pushed = false;
    slot->deadline_ms = mserve_later(mserve_now(driver), MSERVE_ANSWER_MS);
}

static uint8_t store_of(const mserve_slot *slot) {
    return slot->request.path.route == MEDIA_ROUTE_EXPORT ? UPLOAD_STORE_EXPORTS : UPLOAD_STORE_MEDIA;
}

void mserve_want_file(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    uint64_t now = mserve_now(driver);
    mbook_file file = {.email = &slot->email, .media = slot->request.path.number, .store = store_of(slot)};
    bool viewing = slot->request.path.route == MEDIA_ROUTE_ITEM;
    uint32_t permit = viewing ? mbook_permit_find(&driver->permits, &file, now) : MBOOK_NONE;
    if (permit != MBOOK_NONE) {
        mserve_stream_file(driver, index, permit);
    } else if (!mbook_allowed(&driver->rates, &slot->email, MBOOK_ACT_READ, now)) {
        mserve_refuse(driver, index, MEDIA_STATUS_TOO_MANY);
    } else if (mbook_permits_taken(&driver->permits) >= MBOOK_PERMITS) {
        mserve_refuse(driver, index, MEDIA_STATUS_TRY_AGAIN);
    } else {
        mbook_note(&driver->rates, &slot->email, MBOOK_ACT_READ, now);
        mserve_ask(driver, index);
    }
}
