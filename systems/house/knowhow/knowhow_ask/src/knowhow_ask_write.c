#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { STREAM_SHIFT = 32, CREATE_KEYS = 6, UPDATE_KEYS = 7 };

static const char *const create_keys[CREATE_KEYS] = {"title", "body", "steps", "tags", "category", "access"};
static const char *const update_keys[UPDATE_KEYS] = {"article", "title", "body", "steps", "tags", "category", "access"};
static const char *const text_keys[KNOWHOW_KEEP_PARTS] = {"title", "body", "steps", "tags"};

typedef struct knowhow_ask_done {
    const char *head;
    uint32_t article;
    uint32_t version;
    core_str_t title;
} knowhow_ask_done;

static void fill_done(rows *builder, const void *subject) {
    const knowhow_ask_done *done = subject;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, done->head);
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, done->article);
    rows_literal(builder, ", version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, done->version);
    rows_literal(builder, ": ");
    knowhow_ask_put_plain(builder, done->title);
    rows_literal(builder, "\n");
}

bool knowhow_ask_room(const knowhow_ask_run *run, uint32_t article, uint32_t total) {
    if (args_failing(run->reader)) return false;
    if (knowhow_keep_room(run->facts.text, article) >= total + KNOWHOW_KEEP_GAPS) return true;
    args_fail(run->reader, "Refused: the search text of the know-how base is full (2 MiB); nothing was changed.");
    return false;
}

bool knowhow_ask_next_version(const knowhow_ask_run *run, const knowhow_keep_article *article, uint32_t *version) {
    if (args_failing(run->reader)) return false;
    if (article->latest < UINT32_MAX) {
        *version = article->latest + 1u;
        return true;
    }
    knowhow_ask_fail_number(run->reader, "Refused: article ", article->article, " has no version number left; nothing was changed.");
    return false;
}

static uint32_t draft_total(const knowhow_ask_draft *draft) {
    return (uint32_t)draft->event.title_bytes + draft->event.body_bytes + draft->event.steps_bytes + draft->event.tags_bytes;
}

static void copy_parts(unsigned char *tail, const knowhow_ask_draft *draft) {
    uint32_t place = 0;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        if (draft->parts[part].len > 0u) memcpy(tail + place, draft->parts[part].ptr, draft->parts[part].len);
        place += draft->parts[part].len;
    }
}

static bool send_blob(const knowhow_ask_run *run, const knowhow_ask_draft *draft, uint32_t total) {
    uint64_t stream = ((uint64_t)draft->event.article << STREAM_SHIFT) | draft->event.version;
    io_blob_part part = {.starts = run->call->starts, .stream = stream, .index = 0, .bytes = total};
    io_blob_close close = {.starts = run->call->starts, .stream = stream, .parts = 1, .bytes = total};
    unsigned char *tail = knowhow_ask_emit_io_blob_part(run->out, &part, total);
    if (tail == NULL) return false;
    copy_parts(tail, draft);
    ev_commit(run->out);
    return knowhow_ask_emit_io_blob_close(run->out, &close);
}

bool knowhow_ask_send(const knowhow_ask_run *run, const knowhow_ask_draft *draft) {
    uint32_t total = draft_total(draft);
    knowhow_ask_done done = {.head = draft->event.version == 1u ? "Created article " : "Updated article ",
                             .article = draft->event.article, .version = draft->event.version,
                             .title = draft->parts[KNOWHOW_PART_TITLE]};
    rows_reply reply = {.fill = fill_done, .subject = &done};
    unsigned char *tail = knowhow_ask_emit_article_set(run->out, &draft->event, total);
    if (tail == NULL) return false;
    copy_parts(tail, draft);
    ev_commit(run->out);
    if (!send_blob(run, draft, total)) return false;
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
    return true;
}

static void open_article(const knowhow_ask_run *run, knowhow_ask_draft *draft) {
    if (args_failing(run->reader)) return;
    if (knowhow_keep_count(run->facts.book) >= KNOWHOW_KEEP_ARTICLES) {
        args_fail(run->reader, "Refused: the know-how base is full: 512 articles; nothing was changed.");
        return;
    }
    draft->event.article = knowhow_keep_new_id(run->facts.book, run->head->seq);
    if (draft->event.article == 0u) {
        args_fail(run->reader, "Failed: no free article number was found; nothing was changed.");
        return;
    }
    draft->event.version = 1;
    (void)knowhow_ask_room(run, draft->event.article, draft_total(draft));
}

void knowhow_ask_create(const knowhow_ask_run *run) {
    knowhow_ask_draft draft;
    memset(&draft, 0, sizeof draft);
    draft.event = (knowhow_article_set){.editor = run->caller.person, .access = KNOWHOW_ACCESS_STAFF};
    if (knowhow_ask_may_create(run, KNOWHOW_ACCESS_STAFF)) {
        knowhow_ask_known(run, create_keys, CREATE_KEYS);
        (void)knowhow_ask_read_draft(run, &draft, true);
        (void)knowhow_ask_may_create(run, draft.event.access);
        open_article(run, &draft);
    }
    if (knowhow_ask_refused(run)) return;
    (void)knowhow_ask_send(run, &draft);
}

static bool all_texts_given(const knowhow_ask_run *run) {
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        if (args_value(run->reader, text_keys[part]) == NULL) return false;
    }
    return true;
}

static void current_draft(const knowhow_ask_run *run, const knowhow_keep_article *article, knowhow_ask_draft *draft) {
    knowhow_keep_parts parts;
    draft->event = (knowhow_article_set){.article = article->article, .editor = run->caller.person,
                                         .category = article->category, .access = article->access};
    if (knowhow_keep_text_of(run->facts.text, article->article, knowhow_keep_latest(article), &parts)) {
        memcpy(draft->parts, parts.parts, sizeof draft->parts);
        return;
    }
    if (all_texts_given(run)) return;
    knowhow_ask_fail_number(run->reader, "Failed: the current text of article ", article->article,
                            " is not available; give title, body, steps and tags together.");
}

static void update_holds(const knowhow_ask_run *run, const knowhow_keep_article *article, knowhow_ask_draft *draft) {
    bool given = false;
    if (article == NULL || args_failing(run->reader)) return;
    knowhow_ask_known(run, update_keys, UPDATE_KEYS);
    current_draft(run, article, draft);
    given = knowhow_ask_read_draft(run, draft, false);
    if (!given && !args_failing(run->reader)) args_fail(run->reader, "nothing to change: give title, body, steps, tags, category or access");
    if (knowhow_ask_next_version(run, article, &draft->event.version)) {
        (void)knowhow_ask_room(run, article->article, draft_total(draft));
    }
}

void knowhow_ask_update(const knowhow_ask_run *run) {
    knowhow_ask_draft draft;
    uint32_t number = 0;
    const knowhow_keep_article *article = NULL;
    memset(&draft, 0, sizeof draft);
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_UPDATE);
    update_holds(run, article, &draft);
    if (knowhow_ask_refused(run)) return;
    (void)knowhow_ask_send(run, &draft);
}
