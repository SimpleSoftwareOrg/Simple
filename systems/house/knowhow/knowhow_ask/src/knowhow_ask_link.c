#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

enum { LINK_KEYS = 3 };

static const char *const link_keys[LINK_KEYS] = {"article", "target", "linked"};
static const args_field linked_field = {.name = "linked", .wrong = "linked must be true or false"};

static const knowhow_keep_article *target_of(const knowhow_ask_run *run, const knowhow_keep_article *article) {
    uint32_t number = 0;
    if (article == NULL) return NULL;
    knowhow_ask_known(run, link_keys, LINK_KEYS);
    number = knowhow_ask_id(run->reader, "target", true);
    if (number == 0u) return NULL;
    if (number != article->article) return knowhow_ask_article(run, number, HOUSE_KNOWHOW_LINK);
    args_fail(run->reader, "target must be another article than article");
    return NULL;
}

static void room_for(const knowhow_ask_run *run, const knowhow_keep_article *article, uint32_t target, bool linked) {
    if (args_failing(run->reader) || !linked || knowhow_keep_linked(article, target)) return;
    if (knowhow_keep_links(article) < KNOWHOW_KEEP_LINKS) return;
    knowhow_ask_fail_number(run->reader, "Refused: article ", article->article,
                            " already links to 16 articles, the most it can; remove a link first; nothing was changed.");
}

static void link_now(const knowhow_ask_run *run, const knowhow_keep_article *article, uint32_t target, bool linked) {
    knowhow_linked event = {.article = article->article, .target = target, .editor = run->caller.person, .linked = linked};
    knowhow_ask_note note = {.head = "Article ", .first = article->article, .middle = " now links to article ", .second = target,
                             .tail = "."};
    if (knowhow_keep_linked(article, target) == linked) {
        note.middle = linked ? " already links to article " : " does not link to article ";
        note.tail = "; nothing was changed.";
        knowhow_ask_noted(run, &note);
        return;
    }
    if (!linked) note.middle = " no longer links to article ";
    if (knowhow_ask_emit_linked(run->out, &event)) knowhow_ask_noted(run, &note);
}

void knowhow_ask_link(const knowhow_ask_run *run) {
    uint32_t number = 0;
    bool linked = true;
    const knowhow_keep_article *article = NULL;
    const knowhow_keep_article *target = NULL;
    number = knowhow_ask_id(run->reader, "article", true);
    article = knowhow_ask_article(run, number, HOUSE_KNOWHOW_LINK);
    target = target_of(run, article);
    if (target != NULL) {
        linked = args_bool_or(run->reader, &linked_field, true);
        room_for(run, article, target->article, linked);
    }
    if (knowhow_ask_refused(run) || target == NULL) return;
    link_now(run, article, target->article, linked);
}
