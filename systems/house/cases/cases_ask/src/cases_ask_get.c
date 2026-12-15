#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { GET_KEYS = 1 };

static const char *const get_keys[GET_KEYS] = {"case"};
static const char *const reason_words[] = {"legal evidence", "legal evidence", "stated by an owner"};

typedef struct get_shown {
    const cases_ask_run *run;
    const cases_keep_case *found;
    cases_keep_texts texts;
    bool owner;
} get_shown;

static void put_title(rows *builder, const get_shown *shown) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Case ");
    cases_ask_put_case(builder, shown->found, shown->owner);
    rows_literal(builder, ": ");
    cases_words_put_plain(builder, shown->texts.title);
    rows_literal(builder, "\nStatus ");
    cases_words_put_status(builder, shown->found->status);
    rows_literal(builder, "; ");
    cases_words_put_place(builder, shown->found->place);
    if (shown->found->night != 0) {
        rows_literal(builder, "; night of ");
        cases_words_put_day(builder, shown->found->night);
    }
    rows_literal(builder, "\n");
}

static void put_people(rows *builder, const get_shown *shown) {
    const house_roles_book *roles = shown->run->facts.roles;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Opened ");
    cases_words_put_time(builder, shown->found->opened_us);
    rows_literal(builder, " by ");
    cases_words_put_name(builder, roles, shown->found->opener);
    rows_literal(builder, "; changed ");
    cases_words_put_time(builder, shown->found->changed_us);
    if (shown->found->assignee != 0u) {
        rows_literal(builder, "; assigned to ");
        cases_words_put_name(builder, roles, shown->found->assignee);
    }
    rows_literal(builder, "\nKept indefinitely; reason: ");
    rows_literal(builder, reason_words[shown->found->reason <= CASES_REASON_STATED ? shown->found->reason : 0u]);
    rows_literal(builder, "\n");
}

static void put_grant(rows *builder, const get_shown *shown, const cases_keep_grant *grant) {
    rows_literal(builder, "\n- ");
    cases_words_put_name(builder, shown->run->facts.roles, grant->person);
    rows_literal(builder, " (person ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, grant->person);
    rows_literal(builder, "): ");
    cases_words_put_level(builder, grant->level);
    if (grant->end_day == 0) return;
    rows_literal(builder, " until ");
    cases_words_put_day(builder, grant->end_day);
}

static void put_access(rows *builder, const get_shown *shown) {
    const cases_book *book = shown->run->facts.book;
    uint32_t count = cases_keep_grant_count(book);
    uint32_t person = shown->run->caller.person;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, shown->owner ? "Access: the owners" : "Your access:");
    for (uint32_t index = 0; index < count; index++) {
        const cases_keep_grant *grant = &book->grants[index];
        if (grant->case_id != shown->found->case_id || (!shown->owner && grant->person != person)) continue;
        put_grant(builder, shown, grant);
    }
    rows_literal(builder, "\n");
}

static void fill_case(rows *builder, const void *subject) {
    const get_shown *shown = subject;
    put_title(builder, shown);
    put_people(builder, shown);
    put_access(builder, shown);
    if (shown->texts.description.len > 0u) {
        rows_begin(builder, CASES_ASK_SHAPE_LINE);
        rows_literal(builder, "\n");
        rows_text(builder, CASES_ASK_KEY_TEXT, shown->texts.description);
        rows_literal(builder, "\n\n");
    }
    cases_ask_put_file(builder, shown->run, shown->found);
}

void cases_ask_get(const cases_ask_run *run) {
    uint32_t case_id = 0;
    house_case_ask ask = {.action = HOUSE_CASE_GET};
    get_shown shown = {.run = run, .owner = run->caller.role == HOUSE_ROLE_OWNER};
    rows_reply reply = {.fill = fill_case, .subject = &shown};
    cases_ask_known(run, get_keys, GET_KEYS);
    (void)cases_words_id(run->reader, "case", true, &case_id);
    shown.found = cases_ask_case(run, case_id, &ask);
    if (shown.found != NULL && !cases_keep_text_of(run->facts.text, shown.found, &shown.texts)) {
        cases_ask_limit(run, "Failed: the texts of this case were not kept; nothing was shown.");
    }
    if (cases_ask_refused(run)) return;
    run->seen->items = 1;
    cases_ask_reply(run, &reply);
}
