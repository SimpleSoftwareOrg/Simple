#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { STREAM_SHIFT = 32 };

static bool answer_holds(const knowhow_book *book, const knowhow_keep_version *version, const io_blob_stored *event,
                         int64_t now_us) {
    if (version == NULL || version->stored != KNOWHOW_KEEP_WAITING) return false;
    if (event->outcome != IO_STORED_OK || event->source != IO_SOURCE_PARTS) return false;
    if (event->bytes != knowhow_keep_total(version->sizes) || version->starts != book->starts) return false;
    return now_us >= version->time_us && now_us - version->time_us <= KNOWHOW_ASK_WAIT_US;
}

void knowhow_ask_on_io_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out) {
    knowhow_ask_run run = {.call = NULL};
    uint32_t article = (event->stream >> STREAM_SHIFT) & UINT32_MAX;
    uint32_t number = event->stream & UINT32_MAX;
    const knowhow_keep_version *version = NULL;
    knowhow_body_stored stored = {.article = article, .version = number};
    if (!knowhow_ask_open(view, head, out, &run)) return;
    version = knowhow_keep_version_of(knowhow_keep_find(run.facts.book, article), number);
    if (!answer_holds(run.facts.book, version, event, head->time_us)) return;
    stored.bytes = knowhow_keep_total(version->sizes);
    memcpy(stored.hash, event->hash, sizeof stored.hash);
    (void)knowhow_ask_emit_body_stored(out, &stored);
}
