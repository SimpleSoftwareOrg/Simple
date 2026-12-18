#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static const char outsider_read_text[] = "Refused: the know-how base is for staff and owners signed in as a person.";
static const char outsider_write_text[] =
    "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.";
static const char staff_write_text[] = "Refused: only owners can update or restore know-how articles; nothing was changed.";
static const char staff_create_text[] = "Refused: only owners can create owners-only know-how articles; nothing was changed.";

static const char *staff_text(uint8_t action) {
    switch (action) {
    case HOUSE_KNOWHOW_LINK: return "Refused: only owners can link know-how articles; nothing was changed.";
    case HOUSE_KNOWHOW_CHECK: return "Refused: only owners can mark know-how articles checked; nothing was changed.";
    case HOUSE_KNOWHOW_ARCHIVE: return "Refused: only owners can archive know-how articles or bring them back; nothing was changed.";
    case HOUSE_KNOWHOW_REQUIRE: return "Refused: only owners can set the required reading of know-how articles; nothing was changed.";
    default: return staff_write_text;
    }
}

static bool admitted(const house_caller *caller) {
    if (caller->caller_class != HOUSE_CALLER_PERSON || caller->person == 0u || !caller->active) return false;
    return caller->role == HOUSE_ROLE_STAFF || caller->role == HOUSE_ROLE_OWNER;
}

static void fail_refused(const knowhow_ask_run *run, uint8_t action) {
    bool writes = action >= HOUSE_KNOWHOW_CREATE || action == HOUSE_KNOWHOW_READ;
    if (admitted(&run->caller)) {
        args_fail(run->reader, staff_text(action));
        return;
    }
    args_fail(run->reader, writes ? outsider_write_text : outsider_read_text);
}

static void fail_missing(const knowhow_ask_run *run, uint32_t article) {
    knowhow_ask_fail_number(run->reader, "Not found: there is no know-how article ", article, ".");
}

static house_verdict verdict_of(const knowhow_ask_run *run, const knowhow_keep_article *article, uint8_t action) {
    house_article_facts facts = {.access = article == NULL ? 0u : article->access};
    house_knowhow_ask ask = {.article = article == NULL ? NULL : &facts, .action = action};
    return house_access_knowhow(&run->caller, &ask);
}

bool knowhow_ask_allowed(const knowhow_ask_run *run, uint8_t action) {
    house_verdict verdict;
    if (args_failing(run->reader)) return false;
    verdict = verdict_of(run, NULL, action);
    if (verdict.answer == HOUSE_ALLOWED) return true;
    fail_refused(run, action);
    return false;
}

bool knowhow_ask_may_create(const knowhow_ask_run *run, uint8_t access) {
    house_article_facts requested = {.access = access};
    house_knowhow_ask ask = {.article = &requested, .action = HOUSE_KNOWHOW_CREATE};
    if (args_failing(run->reader)) return false;
    if (house_access_knowhow(&run->caller, &ask).answer == HOUSE_ALLOWED) return true;
    args_fail(run->reader, admitted(&run->caller) ? staff_create_text : outsider_write_text);
    return false;
}

const knowhow_keep_article *knowhow_ask_article(const knowhow_ask_run *run, uint32_t article, uint8_t action) {
    const knowhow_keep_article *found = NULL;
    house_verdict verdict;
    if (args_failing(run->reader)) return NULL;
    found = knowhow_keep_find(run->facts.book, article);
    verdict = verdict_of(run, found, action);
    if (verdict.answer == HOUSE_ALLOWED) return found;
    if (verdict.answer == HOUSE_NOT_FOUND && admitted(&run->caller)) {
        fail_missing(run, article);
        return NULL;
    }
    fail_refused(run, action);
    return NULL;
}

bool knowhow_ask_may_see(const knowhow_ask_run *run, const knowhow_keep_article *article) {
    return verdict_of(run, article, HOUSE_KNOWHOW_GET).answer == HOUSE_ALLOWED;
}
