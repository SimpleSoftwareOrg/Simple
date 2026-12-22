#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

static const char VIEW_HEX[16] = "0123456789abcdef";
static const char VIEW_DIGITS[10] = "0123456789";

static const char *const POSTING_OWN_REASONS[] = {
    "Refused: only an active person may use the posting tool.",
    "Refused: you do not have permission for this posting action.",
    "Refused: only a person with the approver right may approve posts.",
    "Refused: this tool is not in the version of the server that runs now.",
    "Failed: the posting tool is not available; nothing was changed.",
    "Refused: invalid argument.",
    "Not found: no post with that id.",
    "Not found: no posts for that event.",
    "Refused: content hash does not match the current revision; review and try again.",
    "Refused: upload the text and pass its blob reference.",
    "Refused: invalid blob reference.",
    "Refused: text blob is not available or size does not match.",
    "Refused: text blob hash does not match.",
    "Refused: invalid period; give start and end UTC seconds with end not before start.",
    "Refused: at most 64 posts may be approved per call.",
    "Refused: post text contains a restricted term.",
    "Refused: post text contains a forbidden price.",
    "Refused: post text is not valid UTF-8.",
    "Refused: every post in the period must be listed with its current content hash.",
    "Refused: post event start is outside the requested period.",
    "Refused: desk cannot type this post.",
    "Refused: desk field object exceeds 8192 bytes.",
};

const char *posting_view_reason_text(uint8_t reason) {
    static const publications_reason pub_codes[22] = {
        PUB_REASON_BAD_ARG, PUB_REASON_BAD_ACTOR, PUB_REASON_WORKER_FORBIDDEN, PUB_REASON_BAD_TRANSITION,
        PUB_REASON_UNKNOWN_LOCKED, PUB_REASON_LIVE_TERMINAL, PUB_REASON_NOT_RETRYABLE, PUB_REASON_NOT_CONFIRMED,
        PUB_REASON_MANUAL_MODE, PUB_REASON_NOT_MANUAL, PUB_REASON_BAD_CHANNEL, PUB_REASON_CHANNEL_MISMATCH,
        PUB_REASON_BAD_KEY, PUB_REASON_NOT_FOUND, PUB_REASON_FULL, PUB_REASON_BAD_FIELD, PUB_REASON_TOO_LONG,
        PUB_REASON_DUPLICATE, PUB_REASON_BAD_MODE, PUB_REASON_BAD_ATTEMPT, PUB_REASON_BAD_POST,
        PUB_REASON_BAD_REVISION,
    };
    if (reason == POSTING_REASON_OK) return "";
    if (reason <= EDITORIAL_REJECTED_BAD_RULE) return posts_reason_text(reason);
    if (reason < POSTING_REASON_CALLER_CLASS) {
        return publications_reason_text(pub_codes[reason - POSTING_REASON_PUB_BASE]);
    }
    if (reason <= POSTING_REASON_DESK_TOO_LONG) {
        return POSTING_OWN_REASONS[reason - POSTING_REASON_CALLER_CLASS];
    }
    return "Refused: unknown reason.";
}

const char *posting_view_post_state_name(uint8_t state) {
    static const char *const names[7] = {"unknown", "draft", "stale", "approved", "scheduled", "rejected", "withdrawn"};
    return state >= 1u && state <= 6u ? names[state] : names[0];
}

const char *posting_view_pub_state_name(uint8_t state) {
    static const char *const names[7] = {"none", "due", "in_flight", "live", "failed", "unknown", "waits_person"};
    return state >= 1u && state <= 6u ? names[state] : names[0];
}

const char *posting_view_pub_action_name(uint8_t state, uint8_t reason) {
    if (state == EDITORIAL_PUB_FAILED_STATE) return "retry";
    if (state == EDITORIAL_PUB_UNKNOWN_STATE) return "check_or_resolve";
    if (state != EDITORIAL_PUB_WAITS_PERSON_STATE) return "none";
    if (reason == EDITORIAL_WAIT_MANUAL) return "record_link";
    if (reason == EDITORIAL_WAIT_UNKNOWN) return "resolve_unknown";
    if (reason == EDITORIAL_WAIT_CHALLENGE) return "complete_challenge";
    if (reason == EDITORIAL_WAIT_AUTH_FAILED) return "refresh_auth";
    if (reason == EDITORIAL_WAIT_DESK_CONTENT) return "fix_desk_content";
    return "review";
}

bool posting_view_narrow_u32(size_t value, uint32_t *out) {
    if (value > UINT32_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool posting_view_narrow_u8(uint32_t value, uint8_t *out) {
    if (value > UINT8_MAX) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

void posting_view_buf_raw(posting_view_buf *buf, const char *text, size_t len) {
    if (len == 0 || text == NULL) return;
    if (buf->used >= buf->cap || len > buf->cap - buf->used) {
        buf->overflow = true;
        return;
    }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

void posting_view_buf_cstr(posting_view_buf *buf, const char *text) {
    if (text != NULL) posting_view_buf_raw(buf, text, strlen(text));
}

void posting_view_buf_hex(posting_view_buf *buf, const uint8_t *bytes, size_t len) {
    char pair[2];
    for (size_t idx = 0; idx < len; idx++) {
        pair[0] = VIEW_HEX[(bytes[idx] >> 4) & 0x0Fu];
        pair[1] = VIEW_HEX[bytes[idx] & 0x0Fu];
        posting_view_buf_raw(buf, pair, 2u);
    }
}

void posting_view_buf_u64(posting_view_buf *buf, uint64_t value) {
    char tmp[20];
    size_t count = 0;
    if (value == 0) { posting_view_buf_raw(buf, "0", 1u); return; }
    while (value > 0 && count < sizeof tmp) {
        tmp[count] = VIEW_DIGITS[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0) {
        count -= 1u;
        posting_view_buf_raw(buf, &tmp[count], 1u);
    }
}

void posting_view_buf_i64(posting_view_buf *buf, int64_t value) {
    uint64_t mag;
    if (value < 0) {
        posting_view_buf_raw(buf, "-", 1u);
        mag = 0u - (uint64_t)value;
        posting_view_buf_u64(buf, mag);
        return;
    }
    posting_view_buf_u64(buf, (uint64_t)value);
}

void posting_view_buf_plain(posting_view_buf *buf, const char *text, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = (unsigned char)text[idx];
        char out_ch = ' ';
        if (byte >= 0x20u && byte != 0x7Fu) out_ch = text[idx];
        posting_view_buf_raw(buf, &out_ch, 1u);
    }
}

void posting_view_buf_digits(posting_view_buf *buf, uint64_t value, uint32_t width) {
    char out[4];
    uint32_t used = width <= sizeof out ? width : 0u;
    for (uint32_t place = used; place > 0u; place--) {
        out[place - 1u] = VIEW_DIGITS[value % 10u];
        value /= 10u;
    }
    posting_view_buf_raw(buf, out, used);
}

void posting_view_buf_day(posting_view_buf *buf, int32_t year, uint8_t month, uint8_t day) {
    posting_view_buf_u64(buf, (uint64_t)year);
    posting_view_buf_raw(buf, "-", 1u);
    posting_view_buf_digits(buf, month, 2u);
    posting_view_buf_raw(buf, "-", 1u);
    posting_view_buf_digits(buf, day, 2u);
}

void posting_view_buf_id(posting_view_buf *buf, const char *label, const uint8_t id_bytes[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_hex(buf, id_bytes, EDITORIAL_ID_BYTES);
}

int64_t posting_view_utc(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

void posting_view_put_more(posting_view_buf *buf, size_t left, size_t next_offset) {
    posting_view_buf_cstr(buf, "more=");
    posting_view_buf_u64(buf, left);
    posting_view_buf_cstr(buf, " offset=");
    posting_view_buf_u64(buf, next_offset);
    posting_view_buf_raw(buf, "\n", 1u);
}

static uint64_t stream_from_hash(const uint8_t hash[IO_HASH_BYTES]) {
    uint64_t stream = 0;
    memcpy(&stream, hash, sizeof stream);
    return stream == 0 ? 1u : stream;
}

bool posting_view_emit_blob(const posting_view_ctx *ctx, const unsigned char *bytes, uint32_t len,
                            uint8_t out_hash[IO_HASH_BYTES]) {
    io_blob_part part;
    io_blob_close close_ev;
    unsigned char *tail;
    uint64_t stream;
    if (!sha256_of(bytes, len, out_hash)) return false;
    if (len == 0 || len > IO_BLOB_PART_MAX) return len == 0;
    stream = stream_from_hash(out_hash);
    part = (io_blob_part){.starts = ctx->answer->call.starts, .stream = stream, .index = 0, .bytes = len};
    tail = posting_view_emit_io_blob_part(ctx->out, &part, len);
    if (tail == NULL) return false;
    memcpy(tail, bytes, len);
    ev_commit(ctx->out);
    close_ev = (io_blob_close){.starts = ctx->answer->call.starts, .stream = stream, .parts = 1u, .bytes = len};
    return posting_view_emit_io_blob_close(ctx->out, &close_ev);
}

void posting_view_put_blob_ref(posting_view_buf *buf, const char *label, const uint8_t hash[IO_HASH_BYTES],
                               uint32_t bytes) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_cstr(buf, ": ");
    posting_view_buf_hex(buf, hash, IO_HASH_BYTES);
    posting_view_buf_cstr(buf, " bytes=");
    posting_view_buf_u64(buf, bytes);
}
