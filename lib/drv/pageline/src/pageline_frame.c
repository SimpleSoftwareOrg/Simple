#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/pageline/src/pageline_internal.h"

enum { PAGELINE_CLOSE_FIN_OP = 0x88, PAGELINE_CLOSE_LEN = 2, PAGELINE_CLOSE_BYTES = 4, PAGELINE_PUMP_ROUNDS = 3 };

size_t pageline_write_close_frame(uint16_t code, uint8_t *out, size_t capacity) {
    if (out == NULL) return 0;
    if (code == PAGELINE_CLOSE_NO_ROOM) {
        if (capacity < PAGELINE_CLOSE_BYTES) return 0;
        out[0] = PAGELINE_CLOSE_FIN_OP;
        out[1] = PAGELINE_CLOSE_LEN;
        core_store_be16(out + PAGELINE_CLOSE_LEN, code);
        return PAGELINE_CLOSE_BYTES;
    }
    return wsframe_write_close(code, (wsframe_bytes){NULL, 0}, out, capacity);
}

bool pageline_send_pending(const pageline_slot *slot) {
    return slot->out_sent < slot->out_len || slot->ctrl_sent < slot->ctrl_len;
}

static bool pageline_rate_take(pageline_slot *slot, uint64_t now_ms) {
    while (slot->rate_count > 0) {
        uint64_t oldest = slot->rate_stamps[slot->rate_first];
        if (now_ms < pageline_later(oldest, PAGELINE_RATE_WINDOW_MS)) break;
        slot->rate_first = core_at_most_u8((slot->rate_first + 1u) % PAGELINE_RATE_MESSAGES, PAGELINE_RATE_MESSAGES);
        slot->rate_count--;
    }
    if (slot->rate_count >= PAGELINE_RATE_MESSAGES) return false;
    slot->rate_stamps[(slot->rate_first + slot->rate_count) % PAGELINE_RATE_MESSAGES] = now_ms;
    slot->rate_count++;
    return true;
}

bool pageline_queue_text(pageline *driver, uint32_t index, const char *text, size_t len) {
    pageline_slot *slot = &driver->slots[index];
    size_t head_len;
    uint64_t now_ms;
    if (slot->out_sent < slot->out_len || len > PAGELINE_OUT_MAX) return false;
    head_len = wsframe_write_text_head(len, slot->out_buf, sizeof slot->out_buf);
    if (head_len == 0 || head_len + len > sizeof slot->out_buf) return false;
    if (len > 0) memcpy(slot->out_buf + head_len, text, len);
    now_ms = pageline_now(driver);
    slot->out_len = head_len + len;
    slot->out_sent = 0;
    slot->send_blocked = false;
    slot->last_sent_ms = now_ms;
    slot->send_stall_ms = pageline_later(now_ms, PAGELINE_STALL_MS);
    return true;
}

void pageline_queue_close(pageline *driver, uint32_t index, uint16_t code) {
    pageline_slot *slot = &driver->slots[index];
    uint64_t now_ms = pageline_now(driver);
    if (slot->phase == PAGELINE_FREE || slot->phase == PAGELINE_CLOSING) return;
    if (slot->phase != PAGELINE_WAIT_GREETING && slot->phase != PAGELINE_OPEN) {
        pageline_close(driver, index);
        return;
    }
    if (slot->out_sent < slot->out_len || slot->ctrl_sent < slot->ctrl_len) {
        slot->close_pending = true;
        slot->close_code = code;
        return;
    }
    slot->ctrl_len = pageline_write_close_frame(code, slot->ctrl_buf, sizeof slot->ctrl_buf);
    slot->ctrl_sent = 0;
    slot->ctrl_blocked = false;
    slot->close_code = code;
    slot->phase = PAGELINE_CLOSING;
    slot->send_stall_ms = pageline_later(now_ms, PAGELINE_STALL_MS);
}

static bool pageline_build_over_json(pageline *driver, uint32_t index, core_buf_t *text) {
    pageline_slot *slot = &driver->slots[index];
    if (!core_buf_init(text, driver->out_json, sizeof driver->out_json)) return false;
    slot->record.last_number++;
    json_w_start(&driver->writer, text);
    json_w_begin_object(&driver->writer);
    json_w_key(&driver->writer, core_str_from_cstr("n"));
    json_w_u64(&driver->writer, slot->record.last_number);
    json_w_key(&driver->writer, core_str_from_cstr("over"));
    json_w_string(&driver->writer, core_str_from_cstr("sign-in"));
    json_w_end_object(&driver->writer);
    return json_w_done(&driver->writer);
}

static bool pageline_write_over(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    core_buf_t text;
    size_t close_len;
    if (!pageline_build_over_json(driver, index, &text)) return false;
    if (!pageline_queue_text(driver, index, driver->out_json, core_buf_len(&text))) return false;
    close_len = pageline_write_close_frame(WSFRAME_CLOSE_POLICY, slot->out_buf + slot->out_len, sizeof slot->out_buf - slot->out_len);
    if (close_len == 0) return false;
    slot->out_len += close_len;
    return true;
}

static void pageline_start_over(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    if (slot->record.over_written) return;
    slot->record.over_queued = true;
    slot->record.owed_changed = 0;
    slot->record.owed_gone = 0;
    slot->record.check_bits = 0;
    slot->record.owed_alive = false;
    if (pageline_send_pending(slot)) return;
    if (!pageline_write_over(driver, index)) {
        pageline_close(driver, index);
        return;
    }
    slot->record.over_written = true;
    slot->close_code = WSFRAME_CLOSE_POLICY;
    slot->phase = PAGELINE_CLOSING;
}

void pageline_queue_over(pageline *driver, uint32_t index) {
    const pageline_slot *slot = &driver->slots[index];
    if (slot->record.over_written) return;
    pageline_start_over(driver, index);
    if (slot->record.over_written) pageline_pump_send(driver, index);
}

static plis_rc_t pageline_send_buffer(pageline *driver, uint32_t index, bool control) {
    pageline_slot *slot = &driver->slots[index];
    uint8_t *buffer = control ? slot->ctrl_buf : slot->out_buf;
    size_t *sent_ptr = control ? &slot->ctrl_sent : &slot->out_sent;
    size_t total = control ? slot->ctrl_len : slot->out_len;
    size_t taken = 0;
    size_t left = total - *sent_ptr;
    plis_rc_t result = plis_send(driver->config.listener, index, (plis_bytes_t){buffer + *sent_ptr, left}, &taken);
    if (result != PLIS_OK) return result;
    if (taken == 0 || taken > left) return PLIS_NET;
    *sent_ptr += taken;
    slot->send_stall_ms = pageline_later(pageline_now(driver), PAGELINE_STALL_MS);
    return PLIS_OK;
}

static void pageline_after_send(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    if (slot->phase == PAGELINE_REFUSE_SEND || slot->phase == PAGELINE_CLOSING) {
        pageline_close(driver, index);
        return;
    }
    if (slot->phase == PAGELINE_UPGRADE_SEND) {
        slot->phase = PAGELINE_WAIT_GREETING;
        return;
    }
    if (slot->record.over_queued) {
        pageline_start_over(driver, index);
        return;
    }
    if (slot->close_pending) {
        slot->close_pending = false;
        pageline_queue_close(driver, index, slot->close_code);
    }
}

static plis_rc_t pageline_drain_one(pageline *driver, uint32_t index, bool control) {
    pageline_slot *slot = &driver->slots[index];
    size_t *sent_ptr = control ? &slot->ctrl_sent : &slot->out_sent;
    size_t *len_ptr = control ? &slot->ctrl_len : &slot->out_len;
    bool *blocked_ptr = control ? &slot->ctrl_blocked : &slot->send_blocked;
    plis_rc_t result = PLIS_OK;
    while (result == PLIS_OK && *sent_ptr < *len_ptr) result = pageline_send_buffer(driver, index, control);
    if (*sent_ptr == *len_ptr) {
        *len_ptr = 0;
        *sent_ptr = 0;
    }
    *blocked_ptr = result == PLIS_AGAIN && *sent_ptr < *len_ptr;
    return result;
}

static bool pageline_pump_once(pageline *driver, uint32_t index) {
    const pageline_slot *slot = &driver->slots[index];
    plis_rc_t result = pageline_drain_one(driver, index, false);
    if (result == PLIS_OK) result = pageline_drain_one(driver, index, true);
    if (result == PLIS_OK) {
        pageline_after_send(driver, index);
        return pageline_send_pending(slot);
    }
    if (result != PLIS_AGAIN || slot->phase == PAGELINE_REFUSE_SEND) pageline_close(driver, index);
    return false;
}

void pageline_pump_send(pageline *driver, uint32_t index) {
    bool more = true;
    for (uint32_t round = 0; more && round < PAGELINE_PUMP_ROUNDS; round++) more = pageline_pump_once(driver, index);
}

static void pageline_handle_ping(pageline *driver, uint32_t index, const wsframe_event *event) {
    pageline_slot *slot = &driver->slots[index];
    slot->last_heard_ms = pageline_now(driver);
    if (slot->ctrl_sent < slot->ctrl_len || slot->record.over_queued) return;
    slot->ctrl_len = wsframe_write_pong(event->payload, slot->ctrl_buf, sizeof slot->ctrl_buf);
    slot->ctrl_sent = 0;
    slot->ctrl_blocked = false;
    slot->send_stall_ms = pageline_later(pageline_now(driver), PAGELINE_STALL_MS);
}

static void pageline_handle_text(pageline *driver, uint32_t index, const wsframe_event *event) {
    pageline_slot *slot = &driver->slots[index];
    pageline_message message;
    uint64_t now_ms = pageline_now(driver);
    if (!pageline_rate_take(slot, now_ms)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_POLICY);
        return;
    }
    if (!pageline_parse_message(driver, event->payload.ptr, event->payload.len, &message)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_BAD_DATA);
        return;
    }
    slot->last_heard_ms = now_ms;
    pageline_handle_message(driver, index, &message);
}

static void pageline_handle_pong(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    uint64_t now_ms = pageline_now(driver);
    if (!pageline_rate_take(slot, now_ms)) {
        pageline_queue_close(driver, index, WSFRAME_CLOSE_POLICY);
        return;
    }
    slot->last_heard_ms = now_ms;
}

static bool pageline_charge_fragments(pageline *driver, uint32_t index, uint32_t added) {
    pageline_slot *slot = &driver->slots[index];
    uint64_t now_ms;
    if (added == 0) return true;
    now_ms = pageline_now(driver);
    for (uint32_t step = 0; step < added; step++) {
        if (!pageline_rate_take(slot, now_ms)) {
            pageline_queue_close(driver, index, WSFRAME_CLOSE_POLICY);
            return false;
        }
    }
    return true;
}

static void pageline_handle_event(pageline *driver, uint32_t index, const wsframe_event *event) {
    if (event->kind == WSFRAME_EVENT_TEXT) {
        pageline_handle_text(driver, index, event);
    } else if (event->kind == WSFRAME_EVENT_PING) {
        pageline_handle_ping(driver, index, event);
    } else if (event->kind == WSFRAME_EVENT_PONG) {
        pageline_handle_pong(driver, index);
    } else if (event->kind == WSFRAME_EVENT_CLOSE) {
        uint16_t code = event->has_close_code ? event->close_code : WSFRAME_CLOSE_NORMAL;
        pageline_queue_close(driver, index, code);
    }
}

static bool pageline_keep_tail(pageline_slot *slot, wsframe_bytes rest) {
    uint16_t stored = 0;
    if (rest.len == 0) return true;
    if (!core_narrow_u16(rest.len, &stored) || rest.len > sizeof slot->in_buf - slot->reader.message_len) return false;
    memmove(slot->in_buf + (sizeof slot->in_buf - rest.len), rest.ptr, rest.len);
    slot->raw_off = core_at_most_u16(sizeof slot->in_buf - rest.len, UINT16_MAX);
    slot->raw_len = stored;
    return true;
}

static bool pageline_can_read_ws(const pageline_slot *slot) {
    bool live_phase = slot->phase == PAGELINE_WAIT_GREETING || slot->phase == PAGELINE_OPEN;
    return live_phase && !slot->record.over_queued;
}

static void pageline_read_error(pageline *driver, uint32_t index, wsframe_read_rc result, uint16_t close_code) {
    if (result == WSFRAME_READ_ERROR) {
        pageline_queue_close(driver, index, close_code);
    } else {
        pageline_close(driver, index);
    }
}

static bool pageline_finish_feed(pageline_slot *slot, wsframe_bytes chunk, bool from_raw) {
    if (!pageline_can_read_ws(slot)) return false;
    if (!from_raw) return pageline_keep_tail(slot, chunk);
    slot->raw_off = core_at_most_u16(slot->raw_off + (slot->raw_len - chunk.len), UINT16_MAX);
    slot->raw_len = core_at_most_u16(chunk.len, UINT16_MAX);
    return true;
}

static bool pageline_feed_ws(pageline *driver, uint32_t index, wsframe_bytes chunk, bool from_raw) {
    pageline_slot *slot = &driver->slots[index];
    while (chunk.len > 0 && pageline_can_read_ws(slot)) {
        wsframe_event event;
        uint32_t before = slot->reader.fragments;
        wsframe_read_rc result = wsframe_read(&slot->reader, &chunk, &event);
        if (!pageline_charge_fragments(driver, index, slot->reader.fragments - before)) return false;
        if (result == WSFRAME_READ_NEED_MORE) break;
        if (result != WSFRAME_READ_EVENT) {
            pageline_read_error(driver, index, result, event.close_code);
            return false;
        }
        pageline_handle_event(driver, index, &event);
        if (event.kind == WSFRAME_EVENT_TEXT && pageline_send_pending(slot)) break;
    }
    return pageline_finish_feed(slot, chunk, from_raw);
}

static bool pageline_wants_read(const pageline_slot *slot) {
    return !pageline_send_pending(slot) && slot->raw_len == 0 && pageline_can_read_ws(slot);
}

static bool pageline_read_ws_chunk(pageline *driver, uint32_t index) {
    size_t got = 0;
    plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){driver->recv_buf, sizeof driver->recv_buf}, &got);
    if (received == PLIS_AGAIN) return false;
    if (received != PLIS_OK || got == 0 || got > sizeof driver->recv_buf) {
        pageline_close(driver, index);
        return false;
    }
    return pageline_feed_ws(driver, index, (wsframe_bytes){driver->recv_buf, got}, false);
}

static bool pageline_read_chunks(pageline *driver, uint32_t index, bool keep, uint32_t *chunks) {
    pageline_slot *slot = &driver->slots[index];
    while (keep && pageline_wants_read(slot) && *chunks < PAGELINE_READ_CHUNKS) {
        keep = pageline_read_ws_chunk(driver, index);
        if (keep) (*chunks)++;
    }
    return keep;
}

void pageline_consume_input(pageline *driver, uint32_t index) {
    pageline_slot *slot = &driver->slots[index];
    bool keep = true;
    uint32_t chunks = 0;
    slot->read_more = false;
    if (slot->raw_len > 0) keep = pageline_feed_ws(driver, index, (wsframe_bytes){slot->in_buf + slot->raw_off, slot->raw_len}, true);
    keep = pageline_read_chunks(driver, index, keep, &chunks);
    if (keep && pageline_wants_read(slot) && chunks == PAGELINE_READ_CHUNKS) slot->read_more = true;
    if (!keep && slot->phase == PAGELINE_CLOSING) pageline_pump_send(driver, index);
}
