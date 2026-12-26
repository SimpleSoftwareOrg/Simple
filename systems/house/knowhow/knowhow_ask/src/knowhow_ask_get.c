#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { GET_KEYS = 4 };

static const char *const get_keys[GET_KEYS] = {"article", "version", "offset", "piece"};

static const knowhow_keep_version *pick_version(const knowhow_ask_run *run, const knowhow_keep_article *article) {
    uint32_t number = 0;
    const knowhow_keep_version *version = NULL;
    if (article == NULL || args_failing(run->reader)) return NULL;
    if (knowhow_ask_id(run->reader, "version", false, &number) == ARGS_FAILED) return NULL;
    version = knowhow_keep_version_of(article, number == 0u ? article->latest : number);
    if (version != NULL) return version;
    knowhow_ask_fail_number(run->reader, "Not found: article ", article->article,
                            " does not keep that version; its history keeps the last 32 versions.");
    return NULL;
}

static bool place_holds(const knowhow_ask_run *run, knowhow_ask_shown *shown) {
    args_rc offset_rc = ARGS_ABSENT;
    args_rc piece_rc = ARGS_ABSENT;
    if (shown->version == NULL || args_failing(run->reader)) return false;
    offset_rc = knowhow_ask_offset(run->reader, &shown->offset);
    piece_rc = knowhow_ask_piece(run->reader, &shown->piece);
    if (offset_rc == ARGS_GIVEN && piece_rc == ARGS_GIVEN) {
        args_fail(run->reader, "give offset or piece, not both");
    } else if (rows_looked(run->call->ticket.conn) && shown->offset > 0u) {
        args_fail(run->reader, "a page asks for a piece, not an offset");
    } else if (offset_rc == ARGS_GIVEN && shown->offset > 0u && shown->offset >= shown->version->sizes[KNOWHOW_PART_BODY]) {
        knowhow_ask_fail_number(run->reader, "offset is past the end of the body, which has ",
                                shown->version->sizes[KNOWHOW_PART_BODY], " bytes");
    }
    return piece_rc == ARGS_GIVEN;
}

static void show_now(const knowhow_ask_run *run, knowhow_ask_shown *shown) {
    rows_reply reply = {.fill = knowhow_ask_fill_article, .subject = shown,
                        .fill_data = knowhow_ask_fill_article_data, .table = &knowhow_columns_get_table};
    run->scratch->offsets[0] = 0;
    run->scratch->offsets[1] = 0;
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}

static void want_version(const knowhow_ask_run *run, const knowhow_ask_shown *shown) {
    knowhow_version_wanted wanted = {.ticket = run->call->ticket, .article = shown->article->article,
                                     .version = shown->version->number, .offset = shown->offset,
                                     .bytes = knowhow_keep_total(shown->version->sizes)};
    memcpy(wanted.hash, shown->version->hash, sizeof wanted.hash);
    (void)knowhow_ask_emit_version_wanted(run->out, &wanted);
}

static bool load_text(const knowhow_ask_run *run, knowhow_ask_shown *shown) {
    uint64_t conn = run->call->ticket.conn;
    if (rows_looked(conn) && shown->version->number != shown->article->latest) {
        knowhow_ask_say(run->out, conn, "Failed: an older version is not on a page yet.", 1);
        return false;
    }
    if (knowhow_keep_text_of(run->facts.text, shown->article->article, shown->version, &shown->parts)) return true;
    if (rows_looked(conn)) {
        knowhow_ask_say(run->out, conn, "Failed: the text of the article is not ready.", 1);
    } else if (shown->piece > 0u) {
        knowhow_ask_say(run->out, conn, "Failed: piece is not available for an older version read from storage.", 1);
    } else if (shown->version->stored == KNOWHOW_KEEP_STORED) {
        want_version(run, shown);
    } else {
        knowhow_ask_say(run->out, conn, "Failed: the text of that version was not stored, so it cannot be shown.", 1);
    }
    return false;
}

static bool piece_holds(const knowhow_ask_run *run, knowhow_ask_shown *shown, bool has_piece) {
    uint32_t total = 0;
    if (!has_piece) return true;
    total = knowhow_columns_find_piece(shown->parts.parts[KNOWHOW_PART_STEPS], shown->parts.parts[KNOWHOW_PART_BODY],
                                       shown->piece, &shown->target);
    if (shown->piece == 0u || shown->piece < total) return true;
    knowhow_ask_fail_number(run->reader, "piece is past the end of the article, which has ", total, " pieces");
    return !knowhow_ask_refused(run);
}

void knowhow_ask_get(const knowhow_ask_run *run) {
    uint32_t number = 0;
    bool has_piece = false;
    knowhow_ask_shown shown = {.facts = &run->facts, .scratch = run->scratch,
                               .today = knowhow_columns_today(run->head->time_us), .caller = run->caller};
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    shown.article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_GET);
    if (shown.article != NULL) knowhow_ask_known(run, get_keys, GET_KEYS);
    shown.version = pick_version(run, shown.article);
    has_piece = place_holds(run, &shown);
    if (knowhow_ask_refused(run) || !load_text(run, &shown)) return;
    if (!piece_holds(run, &shown, has_piece)) return;
    show_now(run, &shown);
}
