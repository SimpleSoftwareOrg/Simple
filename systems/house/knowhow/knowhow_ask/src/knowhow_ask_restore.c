#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { RESTORE_KEYS = 2 };

static const char *const restore_keys[RESTORE_KEYS] = {"article", "version"};
static const char unreadable_text[] = "Failed: the stored text of that version could not be read; nothing was changed.";

typedef struct restored_line {
    uint32_t article;
    uint32_t from;
    uint32_t into;
    uint32_t reserved;
    core_str_t title;
} restored_line;

static void fill_restored(rows *builder, const void *subject) {
    const restored_line *line = subject;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Restored article ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, line->article);
    rows_literal(builder, ": version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, line->from);
    rows_literal(builder, " is now version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, line->into);
    rows_literal(builder, ": ");
    knowhow_ask_put_plain(builder, line->title);
    rows_literal(builder, "\n");
}

static const knowhow_keep_version *restorable(const knowhow_ask_run *run, const knowhow_keep_article *article) {
    uint32_t number = 0;
    uint32_t next = 0;
    const knowhow_keep_version *version = NULL;
    if (article == NULL || knowhow_ask_id(run->reader, "version", true, &number) != ARGS_GIVEN) return NULL;
    version = knowhow_keep_version_of(article, number);
    if (version == NULL) {
        knowhow_ask_fail_number(run->reader, "Not found: article ", article->article,
                                " does not keep that version; its history keeps the last 32 versions.");
    } else if (number == article->latest) {
        knowhow_ask_fail_number(run->reader, "version ", number, " is already the current version; nothing was changed");
    } else if (version->stored != KNOWHOW_KEEP_STORED) {
        args_fail(run->reader, "Refused: the text of that version was not stored, so it cannot be restored; nothing was changed.");
    } else if (knowhow_ask_next_version(run, article, &next)) {
        (void)knowhow_ask_room(run, article->article, knowhow_keep_total(version->sizes));
    }
    return args_failing(run->reader) ? NULL : version;
}

void knowhow_ask_restore(const knowhow_ask_run *run) {
    uint32_t number = 0;
    const knowhow_keep_article *article = NULL;
    const knowhow_keep_version *version = NULL;
    knowhow_version_wanted wanted;
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_RESTORE);
    if (article != NULL) knowhow_ask_known(run, restore_keys, RESTORE_KEYS);
    version = restorable(run, article);
    if (knowhow_ask_refused(run) || version == NULL) return;
    wanted = (knowhow_version_wanted){.ticket = run->call->ticket, .article = number, .version = version->number,
                                      .bytes = knowhow_keep_total(version->sizes)};
    memcpy(wanted.hash, version->hash, sizeof wanted.hash);
    (void)knowhow_ask_emit_version_wanted(run->out, &wanted);
}

static void copy_parts(unsigned char *tail, const knowhow_keep_parts *parts) {
    uint32_t place = 0;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        if (parts->parts[part].len > 0u) memcpy(tail + place, parts->parts[part].ptr, parts->parts[part].len);
        place += parts->parts[part].len & UINT32_MAX;
    }
}

static void restore_now(const knowhow_ask_run *run, const knowhow_version_wanted *event, const knowhow_ask_shown *shown) {
    const knowhow_keep_version *old = shown->version;
    knowhow_article_set set = {.article = event->article, .version = shown->article->latest + 1u, .editor = event->ticket.person,
                               .category = shown->article->category, .access = shown->article->access,
                               .flags = KNOWHOW_FLAG_RESTORED, .title_bytes = old->sizes[KNOWHOW_PART_TITLE],
                               .body_bytes = old->sizes[KNOWHOW_PART_BODY], .steps_bytes = old->sizes[KNOWHOW_PART_STEPS],
                               .tags_bytes = old->sizes[KNOWHOW_PART_TAGS]};
    knowhow_body_stored stored = {.article = event->article, .version = set.version, .bytes = event->bytes};
    restored_line line = {.article = event->article, .from = old->number, .into = set.version,
                          .title = shown->parts.parts[KNOWHOW_PART_TITLE]};
    rows_reply reply = {.fill = fill_restored, .subject = &line};
    unsigned char *tail = knowhow_ask_emit_article_set(run->out, &set, event->bytes);
    if (tail == NULL) return;
    copy_parts(tail, &shown->parts);
    ev_commit(run->out);
    memcpy(stored.hash, old->hash, sizeof stored.hash);
    if (!knowhow_ask_emit_body_stored(run->out, &stored)) return;
    knowhow_ask_reply(run->out, event->ticket.conn, &reply);
}

static bool found_wanted(const ev_view *view, const knowhow_ask_run *run, const knowhow_version_wanted *event,
                         knowhow_ask_shown *shown) {
    uint32_t bytes = 0;
    const unsigned char *blob = NULL;
    shown->article = knowhow_keep_find(run->facts.book, event->article);
    shown->version = knowhow_keep_version_of(shown->article, event->version);
    if (shown->version == NULL || shown->version->stored != KNOWHOW_KEEP_STORED) return false;
    if (memcmp(shown->version->hash, event->hash, sizeof event->hash) != 0) return false;
    if (event->ticket.tool == KNOWHOW_TOOL_RESTORE && shown->article->latest == UINT32_MAX) return false;
    blob = ev_view_blob(view, event->hash, &bytes);
    return bytes == event->bytes && knowhow_ask_split(shown->version, blob, bytes, &shown->parts);
}

void knowhow_ask_on_version_wanted(const ev_view *view, const ev_head *head, const knowhow_version_wanted *event, ev_out *out) {
    knowhow_ask_run run = {.call = NULL};
    knowhow_ask_shown shown = {.facts = &run.facts, .offset = event->offset, .today = knowhow_columns_today(head->time_us)};
    rows_reply reply = {.fill = knowhow_ask_fill_article, .subject = &shown};
    if (event->ticket.tool != KNOWHOW_TOOL_GET && event->ticket.tool != KNOWHOW_TOOL_RESTORE) return;
    if (!knowhow_ask_open(view, head, out, &run) || !found_wanted(view, &run, event, &shown)) {
        knowhow_ask_say(out, event->ticket.conn, unreadable_text, 1);
        return;
    }
    shown.caller = house_roles_caller(run.facts.roles, &event->ticket);
    if (event->ticket.tool == KNOWHOW_TOOL_GET) {
        knowhow_ask_reply(out, event->ticket.conn, &reply);
        return;
    }
    restore_now(&run, event, &shown);
}
