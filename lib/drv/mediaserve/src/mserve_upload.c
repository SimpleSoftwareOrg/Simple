#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { GOING = 0, REPLY_BYTES = 64 };

static uint32_t row_of(const mserve *driver, uint32_t index) {
    const mserve_slot *slot = &driver->slots[index];
    return mbook_upload_find(&driver->uploads, slot->request.path.number, &slot->email);
}

static uint16_t open_status(const mserve *driver, uint32_t index) {
    const mserve_slot *slot = &driver->slots[index];
    if (!mbook_allowed(&driver->rates, &slot->email, MBOOK_ACT_OPEN, mserve_now(driver))) return MEDIA_STATUS_TOO_MANY;
    return mbook_upload_at(&driver->uploads, MBOOK_STAGE_FREE) == MBOOK_NONE ? MEDIA_STATUS_TRY_AGAIN : GOING;
}

static uint16_t part_status(const mserve *driver, uint32_t index) {
    const media_request *request = &driver->slots[index].request;
    uint32_t row = row_of(driver, index);
    uint32_t bytes = mbook_upload_part_bytes(&driver->uploads, row, request->path.part);
    if (row == MBOOK_NONE) return MEDIA_STATUS_NOT_FOUND;
    if (driver->uploads.rows[row].stage != MBOOK_STAGE_TAKING) return MEDIA_STATUS_CONFLICT;
    return bytes == 0 || bytes != request->body_bytes ? MEDIA_STATUS_BAD_REQUEST : GOING;
}

static uint16_t done_status(const mserve *driver, uint32_t index) {
    uint32_t row = row_of(driver, index);
    if (row == MBOOK_NONE) return MEDIA_STATUS_NOT_FOUND;
    if (driver->uploads.rows[row].stage != MBOOK_STAGE_TAKING) return MEDIA_STATUS_CONFLICT;
    return mbook_upload_complete(&driver->uploads, row) ? GOING : MEDIA_STATUS_CONFLICT;
}

static uint16_t status_of(const mserve *driver, uint32_t index) {
    media_route route = driver->slots[index].request.path.route;
    if (!driver->config.uploads) return MEDIA_STATUS_NOT_FOUND;
    if (route == MEDIA_ROUTE_OPEN) return open_status(driver, index);
    return route == MEDIA_ROUTE_PART ? part_status(driver, index) : done_status(driver, index);
}

void mserve_upload_want(mserve *driver, uint32_t index) {
    uint16_t status = status_of(driver, index);
    if (status == GOING) {
        mserve_body_begin(driver, index);
    } else {
        mserve_said(driver, index, status);
    }
}

static uint16_t opened(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    uint64_t now = mserve_now(driver);
    mbook_upload row = {.since_ms = now, .conn = slot->conn, .email = slot->email};
    if (!mserve_wish_read(slot->window.bytes, slot->received, &slot->wish) || slot->wish.bytes == 0) return MEDIA_STATUS_BAD_REQUEST;
    if (slot->wish.bytes > MEDIA_TOTAL_BYTES_MAX) return MEDIA_STATUS_TOO_LARGE;
    row.bytes = slot->wish.bytes;
    if (mbook_upload_open(&driver->uploads, &row) == MBOOK_NONE) return MEDIA_STATUS_TRY_AGAIN;
    mbook_note(&driver->rates, &slot->email, MBOOK_ACT_OPEN, now);
    mserve_ask(driver, index);
    return GOING;
}

static uint16_t written(media_outcome outcome) {
    if (outcome == MEDIA_OK) return GOING;
    if (outcome == MEDIA_NO_ROOM) return MEDIA_STATUS_NO_ROOM;
    return outcome == MEDIA_DISK ? MEDIA_STATUS_INTERNAL : MEDIA_STATUS_CONFLICT;
}

static uint16_t part_taken(mserve *driver, uint32_t index) {
    const mserve_slot *slot = &driver->slots[index];
    media_part_id part = {.upload = slot->request.path.number, .part = slot->request.path.part};
    uint16_t status;
    char storage[REPLY_BYTES];
    core_buf_t reply;
    if (driver->config.media->ready) {
        mserve_sure(driver);
        if (driver->list_failed) return MEDIA_STATUS_INTERNAL;
    }
    status = written(media_part_write(driver->config.media, part, slot->window.bytes, slot->received));
    if (status != GOING) return status;
    if (!mbook_upload_mark(&driver->uploads, row_of(driver, index), part.part)) return MEDIA_STATUS_NOT_FOUND;
    CORE_BUF_START(&reply, storage);
    core_buf_put_str(&reply, core_str_from_cstr("{\"part\":"));
    core_buf_put_u64(&reply, part.part);
    core_buf_put_char(&reply, '}');
    mserve_json(driver, index, &reply);
    return GOING;
}

static uint16_t ended(mserve *driver, uint32_t index) {
    const mserve_slot *slot = &driver->slots[index];
    mbook_upload *row = &driver->uploads.rows[row_of(driver, index)];
    if (!mserve_nothing_read(slot->window.bytes, slot->received)) return MEDIA_STATUS_BAD_REQUEST;
    row->conn = slot->conn;
    row->stage = MBOOK_STAGE_ENDING;
    mserve_ask(driver, index);
    return GOING;
}

void mserve_upload_received(mserve *driver, uint32_t index) {
    media_route route = driver->slots[index].request.path.route;
    uint16_t status = status_of(driver, index);
    if (status == GOING && route == MEDIA_ROUTE_OPEN) status = opened(driver, index);
    else if (status == GOING && route == MEDIA_ROUTE_PART) status = part_taken(driver, index);
    else if (status == GOING) status = ended(driver, index);
    if (status != GOING) mserve_said(driver, index, status);
}

void mserve_upload_unasked(mserve *driver, uint64_t conn) {
    uint32_t row = mbook_upload_of(&driver->uploads, conn);
    if (row == MBOOK_NONE) return;
    if (driver->uploads.rows[row].stage == MBOOK_STAGE_ASKED) mbook_upload_free(&driver->uploads, row);
    else if (driver->uploads.rows[row].stage == MBOOK_STAGE_ENDING) driver->uploads.rows[row].stage = MBOOK_STAGE_TAKING;
}
