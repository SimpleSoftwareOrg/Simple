#include <string.h>

#include "lib/drv/uistream/src/uistream_internal.h"

static void tell(const uistream *stream, const uistream_note *note) {
    const uistream_watch *watch = &stream->config.watch;
    if (watch->noted != NULL) watch->noted(watch->context, note);
}

void uistream_note_line(const uistream *stream, uistream_slot *open, uint32_t len) {
    open->lines_in++;
    tell(stream, &(uistream_note){.conn = open->conn, .number = open->lines_in, .line = open->read, .len = len,
                                  .way = UISTREAM_RECEIVED});
}

void uistream_note_queued(const uistream *stream, uistream_slot *open, uint32_t len) {
    if (stream->config.watch.noted == NULL) return;
    open->unit_lens[open->unit_count] = len;
    open->unit_count++;
}

static void unit_left(const uistream *stream, uistream_slot *open, uint32_t len) {
    open->units_out++;
    tell(stream, &(uistream_note){.conn = open->conn, .number = open->units_out,
                                  .line = open->send + open->send_start, .len = len, .way = UISTREAM_SENT});
    open->send_start += len;
}

void uistream_note_sent(const uistream *stream, uistream_slot *open) {
    uint32_t done = 0u;
    if (stream->config.watch.noted == NULL) {
        open->send_start = open->send_off;
        return;
    }
    while (done < open->unit_count && open->send_off - open->send_start >= open->unit_lens[done]) {
        unit_left(stream, open, open->unit_lens[done]);
        done++;
    }
    open->unit_count -= done;
    memmove(open->unit_lens, open->unit_lens + done, open->unit_count * sizeof open->unit_lens[0]);
}
