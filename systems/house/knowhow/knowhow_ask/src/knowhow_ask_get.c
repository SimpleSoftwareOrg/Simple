#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { GET_KEYS = 3 };

static const char *const get_keys[GET_KEYS] = {"article", "version", "offset"};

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

static void offset_holds(const knowhow_ask_run *run, const knowhow_keep_version *version, uint32_t *offset) {
    if (version == NULL || knowhow_ask_offset(run->reader, offset) != ARGS_GIVEN) return;
    if (*offset == 0u || *offset < version->sizes[KNOWHOW_PART_BODY]) return;
    knowhow_ask_fail_number(run->reader, "offset is past the end of the body, which has ", version->sizes[KNOWHOW_PART_BODY], " bytes");
}

static void show_now(const knowhow_ask_run *run, knowhow_ask_shown *shown) {
    rows_reply reply = {.fill = knowhow_ask_fill_article, .subject = shown};
    knowhow_ask_reply(run->out, run->call->ticket.conn, &reply);
}

static void want_version(const knowhow_ask_run *run, const knowhow_ask_shown *shown) {
    knowhow_version_wanted wanted = {.ticket = run->call->ticket, .article = shown->article->article,
                                     .version = shown->version->number, .offset = shown->offset,
                                     .bytes = knowhow_keep_total(shown->version->sizes)};
    memcpy(wanted.hash, shown->version->hash, sizeof wanted.hash);
    (void)knowhow_ask_emit_version_wanted(run->out, &wanted);
}

void knowhow_ask_get(const knowhow_ask_run *run) {
    uint32_t number = 0;
    knowhow_ask_shown shown = {.facts = &run->facts, .today = knowhow_columns_today(run->head->time_us), .caller = run->caller};
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    shown.article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_GET);
    if (shown.article != NULL) knowhow_ask_known(run, get_keys, GET_KEYS);
    shown.version = pick_version(run, shown.article);
    offset_holds(run, shown.version, &shown.offset);
    if (knowhow_ask_refused(run)) return;
    if (knowhow_keep_text_of(run->facts.text, number, shown.version, &shown.parts)) {
        show_now(run, &shown);
    } else if (shown.version->stored == KNOWHOW_KEEP_STORED) {
        want_version(run, &shown);
    } else {
        knowhow_ask_say(run->out, run->call->ticket.conn, "Failed: the text of that version was not stored, so it cannot be shown.", 1);
    }
}
