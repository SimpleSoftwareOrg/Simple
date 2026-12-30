#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_reply_pages/posting_reply_pages.h"

bool posting_reply_pages_is_watch_answer(const editorial_posting_answered *event) {
    if (event == NULL || event->outcome != POSTING_OUTCOME_OK) return false;
    return event->action == POSTING_TOOL_ALERTS || event->action == POSTING_TOOL_WHERE;
}

static void posting_reply_pages_send_reply(const posting_reply_io *reply_io, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, reply_io->conn, &fixed);
    unsigned char *tail = reply_io->emit_call_reply(reply_io->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0) rows_fill_asked(reply, &fixed, tail);
    ev_commit(reply_io->out);
}

void posting_reply_pages_send_text(const posting_reply_io *reply_io, core_str_t text, uint8_t is_error) {
    rows_reply reply = {.fill = posting_page_fill_text_line, .subject = &text, .is_error = is_error};
    posting_reply_pages_send_reply(reply_io, &reply);
}

void posting_reply_pages_send_unavailable(const posting_reply_io *reply_io) {
    core_str_t msg = core_str_from_cstr("Failed: the posting tool is not available; nothing was changed.\n");
    posting_reply_pages_send_text(reply_io, msg, 1u);
}

bool posting_reply_pages_emit_blob(const posting_reply_io *reply_io, const unsigned char *bytes, uint32_t len,
                                   uint8_t out_hash[IO_HASH_BYTES]) {
    io_blob_part part;
    io_blob_close close_ev;
    unsigned char *tail;
    uint64_t stream;
    if (!sha256_of(bytes, len, out_hash)) return false;
    if (len == 0 || len > IO_BLOB_PART_MAX) return len == 0;
    stream = posting_lines_stream_from_hash(out_hash);
    part = (io_blob_part){.starts = reply_io->starts, .stream = stream, .index = 0, .bytes = len};
    tail = reply_io->emit_blob_part(reply_io->out, &part, len);
    if (tail == NULL) return false;
    memcpy(tail, bytes, len);
    ev_commit(reply_io->out);
    close_ev = (io_blob_close){.starts = reply_io->starts, .stream = stream, .parts = 1u, .bytes = len};
    return reply_io->emit_blob_close(reply_io->out, &close_ev);
}

static void posting_reply_pages_send_part(const posting_reply_io *reply_io, const posting_reply_buffers *buffers,
                                          const posting_reply_pages_spec *pages, size_t limit) {
    posting_view_buf list = {.data = (char *)buffers->list_buf, .cap = buffers->list_cap};
    posting_view_buf reply = {.data = buffers->reply_buf, .cap = buffers->reply_cap};
    uint32_t list_len = 0;
    size_t shown;
    size_t listed = pages->rows(pages->ctx, pages->offset, POSTING_REPLY_PAGES_BLOB_ROWS_MAX, &list);
    if (!core_narrow_u32(list.used, &list_len)) return;
    if (!posting_reply_pages_emit_blob(reply_io, buffers->list_buf, list_len, buffers->blob_hash)) return;
    pages->head(&reply, pages->ctx, pages->total);
    posting_lines_put_blob_ref(&reply, "list_blob", buffers->blob_hash, list_len);
    if (pages->offset + listed < pages->total) posting_view_buf_cstr(&reply, " truncated=1");
    posting_view_buf_raw(&reply, "\n", 1u);
    reply.cap = buffers->reply_cap - POSTING_REPLY_PAGES_MORE_ROOM;
    shown = pages->rows(pages->ctx, pages->offset, limit, &reply);
    reply.cap = buffers->reply_cap;
    reply.overflow = false;
    posting_view_put_more(&reply, pages->total - pages->offset - shown, pages->offset + shown);
    posting_reply_pages_send_text(reply_io, (core_str_t){reply.data, reply.used}, 0);
}

void posting_reply_pages_render(const posting_reply_io *reply_io, const posting_reply_buffers *buffers,
                                const posting_reply_pages_spec *pages) {
    size_t limit = pages->limit;
    size_t shown;
    posting_view_buf reply = {.data = buffers->reply_buf, .cap = buffers->reply_cap};
    if (limit == 0 || limit > POSTING_REPLY_PAGES_INLINE_MAX) limit = POSTING_REPLY_PAGES_INLINE_MAX;
    pages->head(&reply, pages->ctx, pages->total);
    if (pages->offset > 0 && pages->offset >= pages->total) posting_view_put_past_end(&reply, pages->offset, pages->total);
    shown = pages->rows(pages->ctx, pages->offset, limit, &reply);
    if (pages->offset < pages->total && pages->offset + shown < pages->total) {
        posting_reply_pages_send_part(reply_io, buffers, pages, limit);
        return;
    }
    posting_reply_pages_send_text(reply_io, (core_str_t){reply.data, reply.used}, 0);
}
