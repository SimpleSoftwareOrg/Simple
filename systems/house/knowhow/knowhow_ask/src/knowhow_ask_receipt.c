#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { READ_KEYS = 2 };

static const char *const read_keys[READ_KEYS] = {"article", "version"};

static void read_holds(const knowhow_ask_run *run, const knowhow_keep_article *article) {
    uint32_t version = 0;
    const knowhow_receipts *receipts = run->facts.receipts;
    if (knowhow_ask_id(run->reader, "version", false, &version) == ARGS_GIVEN && version != article->latest) {
        knowhow_ask_fail_number(run->reader, "Refused: version ", version,
                                " is not the current version; read the current version and mark that; nothing was changed.");
    }
    if (args_failing(run->reader)) return;
    if (!knowhow_keep_reader_room(receipts, run->caller.person)) {
        args_fail(run->reader, "Refused: read marks are kept for 64 people and all 64 places are taken; nothing was changed.");
    } else if (knowhow_keep_receipt(receipts, article->article) == NULL && receipts->count >= KNOWHOW_KEEP_ARTICLES) {
        args_fail(run->reader, "Failed: the read marks are full; nothing was changed.");
    }
}

static void read_now(const knowhow_ask_run *run, const knowhow_keep_article *article) {
    knowhow_read event = {.article = article->article, .version = article->latest, .person = run->caller.person};
    knowhow_ask_note note = {.head = "Article ", .first = article->article, .middle = ", version ", .second = article->latest,
                             .tail = ", is marked read by you."};
    if (knowhow_keep_has_read(run->facts.receipts, article->article, article->latest, run->caller.person)) {
        note.tail = ", was already marked read by you; nothing was changed.";
        knowhow_ask_noted(run, &note);
        return;
    }
    if (knowhow_ask_emit_read(run->out, &event)) knowhow_ask_noted(run, &note);
}

void knowhow_ask_mark_read(const knowhow_ask_run *run) {
    uint32_t number = 0;
    const knowhow_keep_article *article = NULL;
    (void)knowhow_ask_id(run->reader, "article", true, &number);
    article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_READ);
    if (article != NULL) {
        knowhow_ask_known(run, read_keys, READ_KEYS);
        read_holds(run, article);
    }
    if (knowhow_ask_refused(run) || article == NULL) return;
    read_now(run, article);
}
