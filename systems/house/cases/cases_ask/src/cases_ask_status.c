#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

typedef struct status_shown {
    const cases_ask_run *run;
    uint32_t seen;
} status_shown;

static void put_tables(rows *builder, const cases_ask_facts *facts) {
    const cases_text *text = facts->text;
    cases_file_books books = {.people = facts->people, .entries = facts->entries, .actions = facts->actions};
    cases_words_table tables[] = {
        {"Cases: ", "the cases", cases_keep_count(facts->book), CASES_KEEP_CASES},
        {"Grants: ", "the grants", cases_keep_grant_count(facts->book), CASES_KEEP_GRANTS},
        {"Case text bytes: ", "the case texts", text->used < CASES_KEEP_POOL_BYTES ? text->used : CASES_KEEP_POOL_BYTES, CASES_KEEP_POOL_BYTES},
    };
    for (uint32_t index = 0; index < sizeof tables / sizeof tables[0]; index++) cases_words_put_table(builder, &tables[index]);
    cases_file_show_tables(builder, &books);
}

static void fill_status(rows *builder, const void *subject) {
    const status_shown *shown = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "The case files are open: cases, profiles, roles, entries, actions, outcomes and bans. Cases are kept indefinitely.\n");
    if (shown->run->caller.role == HOUSE_ROLE_OWNER) {
        put_tables(builder, &shown->run->facts);
        return;
    }
    rows_literal(builder, "Cases you may see: ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, shown->seen);
    rows_literal(builder, ".\n");
}

static uint32_t seen_count(const cases_ask_run *run) {
    const cases_book *book = run->facts.book;
    uint32_t count = cases_keep_count(book);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (cases_ask_may_see(run, &book->cases[index])) seen++;
    }
    return seen;
}

void cases_ask_status(const cases_ask_run *run) {
    status_shown shown = {.run = run};
    rows_reply reply = {.fill = fill_status, .subject = &shown};
    cases_ask_known(run, NULL, 0);
    if (cases_ask_allowed(run, HOUSE_CASE_LIST)) shown.seen = seen_count(run);
    if (cases_ask_refused(run)) return;
    cases_ask_reply(run, &reply);
}
