#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

void mserve_answer(mserve *driver, uint32_t index, const media_answer *answer) {
    mserve_slot *slot = &driver->slots[index];
    uint64_t now = mserve_now(driver);
    size_t len = media_answer_write(answer, slot->head, sizeof slot->head);
    if (len == 0) {
        mserve_close(driver, index);
        return;
    }
    slot->head_len = len;
    slot->head_sent = 0;
    slot->phase = MSERVE_SENDING;
    slot->drain = answer->kind == MEDIA_ANSWER_ERROR;
    slot->blocked = false;
    slot->deadline_ms = mserve_later(now, MSERVE_STALL_MS);
    slot->until_ms = mserve_later(now, MSERVE_STREAM_MS);
}

void mserve_refuse(mserve *driver, uint32_t index, uint16_t status) {
    const mserve_slot *slot = &driver->slots[index];
    media_answer answer = {.kind = MEDIA_ANSWER_ERROR, .status = status, .closing = true};
    if (status == MEDIA_STATUS_METHOD) answer.allow = slot->request.allow;
    mserve_answer(driver, index, &answer);
}

void mserve_said(mserve *driver, uint32_t index, uint16_t status) {
    if (status == MEDIA_STATUS_NOT_FOUND) mbook_note(&driver->rates, &driver->slots[index].email, MBOOK_ACT_MISS, mserve_now(driver));
    mserve_refuse(driver, index, status);
}

void mserve_json(mserve *driver, uint32_t index, const core_buf_t *text) {
    mserve_slot *slot = &driver->slots[index];
    core_str_t reply = core_buf_str(text);
    media_answer answer = {.kind = MEDIA_ANSWER_JSON, .status = MEDIA_STATUS_OK, .closing = true, .body_bytes = reply.len};
    memcpy(slot->window.bytes, reply.ptr, reply.len);
    slot->body = slot->window.bytes;
    slot->body_len = reply.len;
    mserve_answer(driver, index, &answer);
}

void mserve_static(mserve *driver, uint32_t index, media_answer_kind kind) {
    mserve_slot *slot = &driver->slots[index];
    mserve_text text = kind == MEDIA_ANSWER_PAGE ? driver->config.page : driver->config.script;
    media_answer answer = {.kind = kind, .status = MEDIA_STATUS_OK, .closing = true, .body_bytes = text.len};
    slot->body = text.bytes;
    slot->body_len = text.len;
    mserve_answer(driver, index, &answer);
}

typedef enum { WRITE_OPEN = 0, WRITE_BLOCKED, WRITE_FAILED } mserve_write;

static mserve_write write_some(mserve *driver, uint32_t index, const unsigned char *bytes, size_t *len) {
    mserve_slot *slot = &driver->slots[index];
    size_t taken = 0;
    plis_rc_t result = plis_send(driver->config.listener, index, (plis_bytes_t){bytes, *len}, &taken);
    *len = 0;
    if (result == PLIS_AGAIN) return WRITE_BLOCKED;
    if (result != PLIS_OK || taken == 0) return WRITE_FAILED;
    *len = taken;
    slot->deadline_ms = mserve_later(mserve_now(driver), MSERVE_STALL_MS);
    return WRITE_OPEN;
}

static mserve_write write_head(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    size_t len = slot->head_len - slot->head_sent;
    mserve_write result = write_some(driver, index, slot->head + slot->head_sent, &len);
    slot->head_sent += len;
    return result;
}

static mserve_write write_body(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    size_t len = slot->body_len;
    mserve_write result = write_some(driver, index, slot->body, &len);
    slot->body += len;
    slot->body_len -= len;
    if (slot->stream.held) mbook_permit_add(&driver->permits, slot->stream.permit, len);
    return result;
}

static mserve_write flush(mserve *driver, uint32_t index) {
    const mserve_slot *slot = &driver->slots[index];
    mserve_write result = WRITE_OPEN;
    while (result == WRITE_OPEN && slot->head_sent < slot->head_len) result = write_head(driver, index);
    while (result == WRITE_OPEN && slot->body_len > 0) result = write_body(driver, index);
    return result;
}

static void finish(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    mserve_stream_end(driver, index, slot->stream.whole ? MBOOK_END_WHOLE : MBOOK_END_PART);
    if (!slot->drain) {
        mserve_close(driver, index);
        return;
    }
    slot->phase = MSERVE_DRAINING;
    slot->deadline_ms = mserve_later(mserve_now(driver), MSERVE_DRAIN_MS);
}

void mserve_send(mserve *driver, uint32_t index) {
    mserve_slot *slot = &driver->slots[index];
    mserve_write result = flush(driver, index);
    uint64_t now = mserve_now(driver);
    slot->blocked = result == WRITE_BLOCKED;
    if (result == WRITE_FAILED || now >= slot->deadline_ms || now >= slot->until_ms) {
        mserve_close(driver, index);
    } else if (result == WRITE_OPEN && slot->stream.left > 0) {
        if (!mserve_stream_next(driver, index)) mserve_close(driver, index);
    } else if (result == WRITE_OPEN) {
        finish(driver, index);
    }
}
