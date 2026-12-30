#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_REPLY_PAGES_POSTING_REPLY_PAGES_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_REPLY_PAGES_POSTING_REPLY_PAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum {
    POSTING_REPLY_PAGES_MORE_ROOM = 64,
    POSTING_REPLY_PAGES_INLINE_MAX = 16,
    POSTING_REPLY_PAGES_BLOB_ROWS_MAX = 512,
    POSTING_REPLY_PAGES_REPLY_MAX = 4096,
    POSTING_REPLY_PAGES_LIST_CAP = IO_BLOB_PART_MAX
};

typedef unsigned char *(*posting_reply_emit_call_fn)(ev_out *out, const call_reply *event, uint32_t tail_bytes);
typedef unsigned char *(*posting_reply_emit_part_fn)(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
typedef bool (*posting_reply_emit_close_fn)(ev_out *out, const io_blob_close *event);

typedef struct posting_reply_io {
    ev_out *out;
    uint64_t conn;
    uint64_t starts;
    posting_reply_emit_call_fn emit_call_reply;
    posting_reply_emit_part_fn emit_blob_part;
    posting_reply_emit_close_fn emit_blob_close;
} posting_reply_io;

typedef struct posting_reply_buffers {
    unsigned char *list_buf;
    char *reply_buf;
    uint8_t *blob_hash;
    size_t list_cap;
    size_t reply_cap;
} posting_reply_buffers;

typedef struct posting_reply_pages_spec {
    const void *ctx;
    void (*head)(posting_view_buf *buf, const void *ctx, size_t total);
    size_t (*rows)(const void *ctx, size_t offset, size_t cap, posting_view_buf *buf);
    size_t total;
    size_t offset;
    size_t limit;
} posting_reply_pages_spec;

__attribute__((warn_unused_result)) bool posting_reply_pages_is_watch_answer(const editorial_posting_answered *event);
void posting_reply_pages_send_text(const posting_reply_io *reply_io, core_str_t text, uint8_t is_error);
void posting_reply_pages_send_unavailable(const posting_reply_io *reply_io);
__attribute__((warn_unused_result)) bool posting_reply_pages_emit_blob(const posting_reply_io *reply_io, const unsigned char *bytes, uint32_t len,
                                                                       uint8_t out_hash[IO_HASH_BYTES]);
void posting_reply_pages_render(const posting_reply_io *reply_io, const posting_reply_buffers *buffers,
                                const posting_reply_pages_spec *pages);

#endif
