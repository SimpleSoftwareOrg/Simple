#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/rows/rows.h"
#include "systems/inbox/mail/inbox_view/src/inbox_view_internal.h"

static const char inbox_view_hex_digits[] = "0123456789abcdef";

static const char *const inbox_view_actions[] = {
    "unknown", "waiting", "get", "seen", "dismiss", "reply_draft", "reply_draft_model",
    "reply_rewrite", "reply_approve", "reply_withdraw", "reply_resolve", "audit"};

static const char *const inbox_view_outcomes[] = {
    "unknown", "allowed", "refused", "not found", "invalid"};

static const char *const inbox_view_owner_refusals[] = {
    "Refused: owner access is required.\n",
    "Refused: owner access is required.\n",
    "Refused: owner access is required.\n",
    "Refused: owner access is required.\n",
    "Refused: owner access is required.\n",
    "Refused: owner access is required.\n",
    "Refused: owner access is required.\n",
    "Refused: only owners can rewrite a reply.\n",
    "Refused: only owners can approve a reply.\n",
    "Refused: only owners can withdraw a reply.\n",
    "Refused: only owners can resolve an unknown reply.\n",
    "Refused: only owners can read the audit.\n"};

bool inbox_view_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0;
    for (size_t index = 0; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool inbox_view_narrow_u16(uint64_t value, uint16_t *out) {
    if (value > UINT16_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

bool inbox_view_narrow_u32(uint64_t value, uint32_t *out) {
    if (value > UINT32_MAX || out == NULL) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

const char *inbox_view_action_name(uint8_t action) {
    size_t count = sizeof inbox_view_actions / sizeof inbox_view_actions[0];
    return action < count ? inbox_view_actions[action] : "unknown";
}

const char *inbox_view_outcome_name(uint8_t outcome) {
    size_t count = sizeof inbox_view_outcomes / sizeof inbox_view_outcomes[0];
    return outcome < count ? inbox_view_outcomes[outcome] : "unknown";
}

const char *inbox_view_not_found_text(void) {
    return "Not found: no such thread.\n";
}

const char *inbox_view_refused_text(void) {
    return "Refused: caller not permitted.\n";
}

const char *inbox_view_owner_only_text(uint8_t action) {
    size_t count = sizeof inbox_view_owner_refusals / sizeof inbox_view_owner_refusals[0];
    return action < count ? inbox_view_owner_refusals[action] : "Refused: owner access is required.\n";
}

void inbox_view_writer_init(inbox_view_writer *writer, unsigned char *bytes, uint32_t capacity) {
    writer->bytes = bytes;
    writer->capacity = capacity;
    writer->used = 0U;
    writer->overflow = false;
    memset(writer->reserved, 0, sizeof writer->reserved);
}

void inbox_view_put_bytes(inbox_view_writer *writer, const void *data, size_t len) {
    uint32_t len_u32 = 0;
    if (writer->overflow || len == 0U) return;
    if (!inbox_view_narrow_u32(len, &len_u32) || len_u32 > writer->capacity - writer->used) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->bytes + writer->used, data, len_u32);
    writer->used += len_u32;
}

void inbox_view_put_cstr(inbox_view_writer *writer, const char *text) {
    if (text == NULL) return;
    inbox_view_put_bytes(writer, text, strlen(text));
}

void inbox_view_put_u64(inbox_view_writer *writer, uint64_t value) {
    static const char decimal[] = "0123456789";
    char digits[20];
    size_t pos = sizeof digits;
    if (value == 0U) {
        inbox_view_put_bytes(writer, "0", 1U);
        return;
    }
    while (value > 0U && pos > 0U) {
        pos -= 1U;
        digits[pos] = decimal[value % 10U];
        value /= 10U;
    }
    inbox_view_put_bytes(writer, digits + pos, sizeof digits - pos);
}

void inbox_view_put_i64(inbox_view_writer *writer, int64_t value) {
    uint64_t mag = 0U;
    if (value < 0) {
        inbox_view_put_bytes(writer, "-", 1U);
        mag = (uint64_t)(-(value + 1)) + 1U;
    } else {
        memcpy(&mag, &value, sizeof mag);
    }
    inbox_view_put_u64(writer, mag);
}

void inbox_view_put_hex(inbox_view_writer *writer, const uint8_t *bytes, size_t count) {
    char pair[2];
    for (size_t index = 0; index < count; index++) {
        pair[0] = inbox_view_hex_digits[(bytes[index] >> 4U) & 0x0FU];
        pair[1] = inbox_view_hex_digits[bytes[index] & 0x0FU];
        inbox_view_put_bytes(writer, pair, 2U);
    }
}

static unsigned char *inbox_view_call_tail(const inbox_view_ctx *ctx, const call_reply *call, uint32_t len) {
    static const unsigned char head[4] = {ROWS_TAG_ROW, 0, 0, ROWS_TAG_LITERAL};
    call_reply fixed = *call;
    unsigned char *tail;
    uint16_t len16 = 0;
    if (len > CALL_REPLY_MAX - 6U) return NULL;
    memcpy(&len16, &len, sizeof len16);
    fixed.bytes = len + 6U;
    tail = inbox_view_emit_call_reply(ctx->out, &fixed, len + 6U);
    if (tail == NULL) return NULL;
    memcpy(tail, head, sizeof head);
    memcpy(tail + 4, &len16, sizeof len16);
    return tail + 6U;
}

void inbox_view_reply_buf(const inbox_view_ctx *ctx, const unsigned char *bytes, uint32_t len, uint16_t rows) {
    call_reply fixed = {.conn = ctx->answer->call.ticket.conn, .is_error = 0U, .overflow = 0U, .rows = rows};
    unsigned char *tail = inbox_view_call_tail(ctx, &fixed, len);
    if (tail == NULL) return;
    if (len > 0U && bytes != NULL) memcpy(tail, bytes, len);
    ev_commit(ctx->out);
}

void inbox_view_reply_text(const inbox_view_ctx *ctx, const char *text, uint8_t is_error, uint16_t rows) {
    uint32_t len = 0;
    call_reply fixed = {.conn = ctx->answer->call.ticket.conn, .is_error = is_error, .overflow = 0U, .rows = rows};
    unsigned char *tail;
    if (!inbox_view_narrow_u32(strlen(text), &len)) return;
    tail = inbox_view_call_tail(ctx, &fixed, len);
    if (tail == NULL) return;
    if (len > 0U) memcpy(tail, text, len);
    ev_commit(ctx->out);
}

static uint64_t inbox_view_stream_of(const uint8_t hash[SHA256_BYTES]) {
    uint64_t stream = 0;
    for (uint32_t index = 0; index < 8U; index++) {
        stream |= ((uint64_t)hash[index]) << (index * 8U);
    }
    return stream;
}

static uint32_t inbox_view_emit_blob_parts(const inbox_view_ctx *ctx, uint64_t stream, uint32_t total) {
    uint32_t offset = 0;
    uint32_t parts = 0;
    while (offset < total && parts < INBOX_VIEW_BLOB_PARTS_MAX) {
        uint32_t chunk = total - offset;
        io_blob_part part;
        unsigned char *tail;
        if (chunk > IO_BLOB_PART_MAX) chunk = IO_BLOB_PART_MAX;
        part = (io_blob_part){.starts = ctx->answer->call.starts, .stream = stream,
                              .index = parts, .bytes = chunk};
        tail = inbox_view_emit_io_blob_part(ctx->out, &part, chunk);
        if (tail == NULL) return 0U;
        memcpy(tail, ctx->scratch->blob + offset, chunk);
        ev_commit(ctx->out);
        offset += chunk;
        parts += 1U;
    }
    return parts;
}

static void inbox_view_put_blob_ref_line(inbox_view_writer *writer, const uint8_t digest[SHA256_BYTES],
                                         uint32_t len, uint32_t shown) {
    inbox_view_put_cstr(writer, "blob ");
    inbox_view_put_hex(writer, digest, SHA256_BYTES);
    inbox_view_put_cstr(writer, " ");
    inbox_view_put_u64(writer, len);
    inbox_view_put_cstr(writer, " bytes (");
    inbox_view_put_u64(writer, shown);
}

static void inbox_view_put_blob_reply(const inbox_view_ctx *ctx, const uint8_t digest[SHA256_BYTES],
                                      uint32_t len, const inbox_view_list_stats *stats) {
    inbox_view_writer writer;
    uint16_t shown_u16 = 0;
    inbox_view_writer_init(&writer, (unsigned char *)ctx->scratch->line, INBOX_VIEW_LINE_CAP);
    inbox_view_put_blob_ref_line(&writer, digest, len, stats->shown);
    inbox_view_put_cstr(&writer, " of ");
    inbox_view_put_u64(&writer, stats->matching);
    inbox_view_put_cstr(&writer, " rows)\n");
    (void)inbox_view_narrow_u16(stats->shown <= UINT16_MAX ? stats->shown : UINT16_MAX, &shown_u16);
    inbox_view_reply_buf(ctx, writer.bytes, writer.used, shown_u16);
}

void inbox_view_reply_blob(const inbox_view_ctx *ctx, uint32_t len, uint32_t shown, uint32_t matching) {
    uint8_t digest[SHA256_BYTES];
    uint64_t stream;
    uint32_t parts;
    io_blob_close close;
    inbox_view_list_stats stats = {.matching = matching, .shown = shown};
    if (len == 0U || !sha256_of(ctx->scratch->blob, len, digest)) return;
    stream = inbox_view_stream_of(digest);
    parts = inbox_view_emit_blob_parts(ctx, stream, len);
    close = (io_blob_close){.starts = ctx->answer->call.starts, .stream = stream,
                            .parts = parts, .bytes = len};
    if (parts == 0U || !inbox_view_emit_io_blob_close(ctx->out, &close)) return;
    inbox_view_put_blob_reply(ctx, digest, len, &stats);
}
