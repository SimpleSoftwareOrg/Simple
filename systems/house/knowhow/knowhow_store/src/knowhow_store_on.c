#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/knowhow/knowhow_store/src/knowhow_store_glue.h"

enum { STREAM_SHIFT = 32 };

typedef struct knowhow_store_facts {
    const knowhow_book *book;
    const knowhow_text *text;
    const knowhow_store_texts *texts;
    uint64_t starts;
} knowhow_store_facts;

typedef struct knowhow_store_found {
    uint32_t article;
    uint32_t version;
    uint32_t bytes;
    knowhow_keep_parts text;
} knowhow_store_found;

static bool open_facts(const ev_view *view, knowhow_store_facts *facts) {
    facts->book = knowhow_store_read_book(view);
    facts->text = knowhow_store_read_text(view);
    facts->texts = knowhow_store_read_texts(view);
    return facts->book != NULL && facts->text != NULL && facts->texts != NULL;
}

static bool left_waiting(const knowhow_store_facts *facts, const knowhow_keep_version *version) {
    return version->stored == KNOWHOW_KEEP_WAITING && version->starts != facts->starts;
}

static bool has_text(const knowhow_store_facts *facts, uint32_t article, const knowhow_keep_version *version,
                     knowhow_store_found *found) {
    *found = (knowhow_store_found){.article = article, .version = version->number, .bytes = knowhow_keep_total(version->sizes)};
    if (knowhow_store_text_of(facts->texts, article, version->number, &found->text.parts[0])) {
        return found->text.parts[0].len == found->bytes;
    }
    return knowhow_keep_text_of(facts->text, article, version, &found->text);
}

static bool next_of(const knowhow_store_facts *facts, const knowhow_keep_article *article, uint32_t after,
                    knowhow_store_found *found) {
    uint32_t kept = knowhow_keep_kept(article);
    for (uint32_t place = 0; place < kept; place++) {
        const knowhow_keep_version *version = &article->versions[place];
        if (version->number <= after || !left_waiting(facts, version)) continue;
        if (has_text(facts, article->article, version, found)) return true;
    }
    return false;
}

static bool next_after(const knowhow_store_facts *facts, uint32_t article, uint32_t version, knowhow_store_found *found) {
    uint32_t count = knowhow_keep_count(facts->book);
    uint32_t index = 0;
    while (index < count && article != 0u && facts->book->articles[index].article != article) index++;
    for (; index < count; index++) {
        const knowhow_keep_article *kept = &facts->book->articles[index];
        if (next_of(facts, kept, kept->article == article ? version : 0u, found)) return true;
    }
    return false;
}

static void write_again(const knowhow_store_facts *facts, const knowhow_store_found *found, ev_out *out) {
    uint64_t stream = ((uint64_t)found->article << STREAM_SHIFT) | found->version;
    io_blob_part part = {.starts = facts->starts, .stream = stream, .index = 0, .bytes = found->bytes};
    io_blob_close close = {.starts = facts->starts, .stream = stream, .parts = 1, .bytes = found->bytes};
    unsigned char *tail = knowhow_store_emit_io_blob_part(out, &part, found->bytes);
    uint32_t place = 0;
    if (tail == NULL) return;
    for (uint32_t piece = 0; piece < KNOWHOW_KEEP_PARTS; piece++) {
        const core_str_t *text = &found->text.parts[piece];
        if (text->len > 0u) memcpy(tail + place, text->ptr, text->len);
        place += core_at_most_u32(text->len, found->bytes - place);
    }
    ev_commit(out);
    knowhow_store_emit_io_blob_close(out, &close);
}

void knowhow_store_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    knowhow_store_facts facts = {.starts = event->starts};
    knowhow_store_found found;
    (void)head;
    if (open_facts(view, &facts) && next_after(&facts, 0, 0, &found)) write_again(&facts, &found, out);
}

static bool confirms(const knowhow_keep_version *version, const io_blob_stored *event) {
    if (event->outcome != IO_STORED_OK || event->source != IO_SOURCE_PARTS) return false;
    return event->bytes == knowhow_keep_total(version->sizes);
}

void knowhow_store_on_io_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out) {
    knowhow_store_facts facts = {.book = NULL};
    knowhow_store_found found;
    knowhow_body_stored stored = {.article = (event->stream >> STREAM_SHIFT) & UINT32_MAX, .version = event->stream & UINT32_MAX};
    const knowhow_keep_version *version = NULL;
    (void)head;
    if (!open_facts(view, &facts)) return;
    facts.starts = facts.book->starts;
    version = knowhow_keep_version_of(knowhow_keep_find(facts.book, stored.article), stored.version);
    if (version == NULL || !left_waiting(&facts, version)) return;
    if (confirms(version, event)) {
        stored.bytes = knowhow_keep_total(version->sizes);
        memcpy(stored.hash, event->hash, sizeof stored.hash);
        knowhow_store_emit_body_stored(out, &stored);
    }
    if (event->outcome == IO_STORED_DISK) return;
    if (next_after(&facts, stored.article, stored.version, &found)) write_again(&facts, &found, out);
}
