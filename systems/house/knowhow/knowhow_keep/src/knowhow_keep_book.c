#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"

static knowhow_keep_article *slot_for(knowhow_book *state, uint32_t article) {
    uint32_t count = knowhow_keep_count(state);
    for (uint32_t index = 0; index < count; index++) {
        if (state->articles[index].article == article) return &state->articles[index];
    }
    if (count >= KNOWHOW_KEEP_ARTICLES) return NULL;
    memset(&state->articles[count], 0, sizeof state->articles[count]);
    return &state->articles[count];
}

static void open_article(knowhow_book *state, knowhow_keep_article *article, const ev_head *head, const knowhow_article_set *event) {
    article->article = event->article;
    article->creator = event->editor;
    article->created_us = head->time_us;
    state->count = knowhow_keep_count(state) + 1u;
}

static void push_version(const knowhow_book *state, knowhow_keep_article *article, const ev_head *head,
                         const knowhow_article_set *event) {
    knowhow_keep_version *version = NULL;
    uint32_t kept = knowhow_keep_kept(article);
    if (kept == KNOWHOW_KEEP_VERSIONS) {
        memmove(&article->versions[0], &article->versions[1], (KNOWHOW_KEEP_VERSIONS - 1u) * sizeof article->versions[0]);
        kept--;
    }
    version = &article->versions[kept];
    *version = (knowhow_keep_version){.seq = head->seq, .time_us = head->time_us, .starts = state->starts,
                                      .number = event->version, .editor = event->editor, .flags = event->flags,
                                      .sizes = {event->title_bytes, event->body_bytes, event->steps_bytes, event->tags_bytes}};
    article->kept = core_at_most_u8(kept + 1u, KNOWHOW_KEEP_VERSIONS);
}

void knowhow_keep_book_on_article_set(knowhow_book *state, const ev_head *head, const knowhow_article_set *event, ev_bytes tail) {
    knowhow_keep_article *article = NULL;
    if (!knowhow_keep_accepts(event, tail.len) || (tail.bytes == NULL && tail.len != 0u)) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    article = slot_for(state, event->article);
    if (article == NULL || (article->article != 0u && event->version <= article->latest)) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    if (article->article == 0u) open_article(state, article, head, event);
    article->latest = event->version;
    article->category = event->category;
    article->access = event->access;
    article->changed_us = head->time_us;
    push_version(state, article, head, event);
    state->seed = knowhow_keep_mix(state->seed ^ head->seq);
}

static knowhow_keep_version *waiting_version(knowhow_book *state, uint32_t article, uint32_t number) {
    uint32_t count = knowhow_keep_count(state);
    for (uint32_t index = 0; index < count; index++) {
        knowhow_keep_article *found = &state->articles[index];
        uint32_t kept = knowhow_keep_kept(found);
        if (found->article != article) continue;
        for (uint32_t place = 0; place < kept; place++) {
            if (found->versions[place].number == number) return &found->versions[place];
        }
    }
    return NULL;
}

void knowhow_keep_book_on_body_stored(knowhow_book *state, const ev_head *head, const knowhow_body_stored *event) {
    knowhow_keep_version *version = waiting_version(state, event->article, event->version);
    (void)head;
    if (version == NULL || version->stored != KNOWHOW_KEEP_WAITING || knowhow_keep_total(version->sizes) != event->bytes) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    memcpy(version->hash, event->hash, sizeof version->hash);
    version->stored = KNOWHOW_KEEP_STORED;
}

void knowhow_keep_book_on_started(knowhow_book *state, const ev_head *head, const ev_started *event) {
    state->starts = event->starts;
    state->seed = knowhow_keep_mix(state->seed ^ head->seq);
}
