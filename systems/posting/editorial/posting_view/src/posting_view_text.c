#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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

int64_t posting_view_utc(int64_t time_us) {
    return time_us == INT64_MIN ? 0 : time_us / 1000000;
}

void posting_view_put_past_end(posting_view_buf *buf, size_t offset, size_t total) {
    posting_view_buf_cstr(buf, "no rows at offset=");
    posting_view_buf_u64(buf, offset);
    posting_view_buf_cstr(buf, "; the list has ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_raw(buf, "\n", 1u);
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
