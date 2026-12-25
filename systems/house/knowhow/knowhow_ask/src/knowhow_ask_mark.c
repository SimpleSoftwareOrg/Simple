#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { CHECK_KEYS = 1, ARCHIVE_KEYS = 2 };

static const char *const check_keys[CHECK_KEYS] = {"article"};
static const char *const archive_keys[ARCHIVE_KEYS] = {"article", "archived"};
static const args_field archived_field = {.name = "archived", .wrong = "archived must be true or false"};

typedef struct checked_line {
    uint32_t article;
    uint32_t version;
    int32_t day;
    uint32_t reserved;
} checked_line;

static void fill_checked(rows *builder, const void *subject) {
    const checked_line *line = subject;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Checked article ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, line->article);
    rows_literal(builder, ", version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, line->version);
    rows_literal(builder, ", on ");
    knowhow_columns_put_day(builder, KNOWHOW_ASK_KEY_TEXT, line->day);
    rows_literal(builder, "; it turns stale on ");
    knowhow_columns_put_day(builder, KNOWHOW_ASK_KEY_TEXT, line->day + KNOWHOW_ASK_STALE_DAYS);
    rows_literal(builder, " unless it is checked again.\n");
}

static void check_now(const knowhow_ask_run *run, const knowhow_keep_article *article, int32_t today) {
    knowhow_checked event = {.article = article->article, .version = article->latest, .checker = run->caller.person, .day = today};
    checked_line line = {.article = article->article, .version = article->latest, .day = today};
    knowhow_ask_note note = {.head = "Article ", .first = article->article, .middle = ", version ", .second = article->latest,
                             .tail = ", was already checked today; nothing was changed."};
    rows_reply reply = {.fill = fill_checked, .subject = &line};
    if (article->marks.checked_day == today && article->marks.checked_version == article->latest) {
        knowhow_ask_noted(run, &note);
        return;
    }
    if (knowhow_ask_emit_checked(run->out, &event)) {
        knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
    }
}

void knowhow_ask_check(const knowhow_ask_run *run) {
    uint32_t number = 0;
    int32_t today = knowhow_columns_today(run->head->time_us);
    const knowhow_keep_article *article = NULL;
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_CHECK);
    if (article != NULL) knowhow_ask_known(run, check_keys, CHECK_KEYS);
    if (article != NULL && !args_failing(run->reader) && (today < KNOWHOW_DAY_MIN || today > KNOWHOW_DAY_MAX)) {
        args_fail(run->reader, "Failed: the server's clock is not in the years 2000 to 2099, so no check was recorded.");
    }
    if (knowhow_ask_refused(run) || article == NULL) return;
    check_now(run, article, today);
}

static void archive_now(const knowhow_ask_run *run, const knowhow_keep_article *article, bool archived) {
    knowhow_archived event = {.article = article->article, .editor = run->caller.person, .archived = archived};
    knowhow_ask_note note = {.head = "Article ", .first = article->article};
    if ((article->marks.archived != 0u) == archived) {
        note.tail = archived ? " is already archived; nothing was changed." : " is not archived; nothing was changed.";
        knowhow_ask_noted(run, &note);
        return;
    }
    note.head = archived ? "Archived article " : "Article ";
    note.tail = archived ? ": list and search leave it out; archive it with archived false to bring it back." : " is back in use.";
    if (knowhow_ask_emit_archived(run->out, &event)) knowhow_ask_noted(run, &note);
}

void knowhow_ask_archive(const knowhow_ask_run *run) {
    uint32_t number = 0;
    bool archived = true;
    const knowhow_keep_article *article = NULL;
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_ARCHIVE);
    if (article != NULL) {
        knowhow_ask_known(run, archive_keys, ARCHIVE_KEYS);
        (void)args_bool(run->reader, &archived_field, &archived);
    }
    if (knowhow_ask_refused(run) || article == NULL) return;
    archive_now(run, article, archived);
}
