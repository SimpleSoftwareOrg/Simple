#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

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
