#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { FULL_PARTS = 5, FULL_SHARE = 4 };

typedef struct status_shown {
    const cases_ask_run *run;
    uint32_t seen;
} status_shown;

typedef struct status_table {
    const char *label;
    const char *full;
    uint32_t used;
    uint32_t most;
} status_table;

bool cases_ask_nearly_full(uint32_t used, uint32_t most) {
    return (uint64_t)used * FULL_PARTS >= (uint64_t)most * FULL_SHARE;
}

static void put_table(rows *builder, const status_table *table) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, table->label);
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, table->used);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, table->most);
    rows_literal(builder, ".\n");
    if (!cases_ask_nearly_full(table->used, table->most)) return;
    rows_literal(builder, "Warning: ");
    rows_literal(builder, table->full);
    rows_literal(builder, " are 80% full or more; when full, new ones are refused and the old ones stay.\n");
}

static uint32_t capped(uint32_t used, uint32_t most) {
    return used < most ? used : most;
}

static void put_file_tables(rows *builder, const cases_ask_run *run) {
    const cases_people *people = run->facts.people;
    const cases_entries *entries = run->facts.entries;
    const cases_actions *actions = run->facts.actions;
    status_table tables[] = {
        {"Profiles: ", "the profiles", capped(people->count, CASES_FILE_PROFILES), CASES_FILE_PROFILES},
        {"Profile roles: ", "the profile roles", capped(people->link_count, CASES_FILE_LINKS), CASES_FILE_LINKS},
        {"Links between cases: ", "the links between cases", capped(people->pair_count, CASES_FILE_PAIRS), CASES_FILE_PAIRS},
        {"Profile text bytes: ", "the profile texts", capped(people->used, CASES_FILE_PEOPLE_POOL), CASES_FILE_PEOPLE_POOL},
        {"Entries: ", "the entries", capped(entries->count, CASES_FILE_ENTRIES), CASES_FILE_ENTRIES},
        {"Entry text bytes: ", "the entry texts", capped(entries->used, CASES_FILE_ENTRY_POOL), CASES_FILE_ENTRY_POOL},
        {"Actions: ", "the actions", capped(actions->action_count, CASES_FILE_ACTIONS), CASES_FILE_ACTIONS},
        {"Outcomes: ", "the outcomes", capped(actions->outcome_count, CASES_FILE_OUTCOMES), CASES_FILE_OUTCOMES},
        {"Action and outcome text bytes: ", "the action and outcome texts", capped(actions->used, CASES_FILE_ACTION_POOL),
         CASES_FILE_ACTION_POOL},
    };
    for (uint32_t index = 0; index < sizeof tables / sizeof tables[0]; index++) put_table(builder, &tables[index]);
}

static void put_tables(rows *builder, const cases_ask_run *run) {
    const cases_text *text = run->facts.text;
    status_table tables[] = {
        {"Cases: ", "the cases", cases_keep_count(run->facts.book), CASES_KEEP_CASES},
        {"Grants: ", "the grants", cases_keep_grant_count(run->facts.book), CASES_KEEP_GRANTS},
        {"Case text bytes: ", "the case texts", capped(text->used, CASES_KEEP_POOL_BYTES), CASES_KEEP_POOL_BYTES},
    };
    for (uint32_t index = 0; index < sizeof tables / sizeof tables[0]; index++) put_table(builder, &tables[index]);
    put_file_tables(builder, run);
}

static void fill_status(rows *builder, const void *subject) {
    const status_shown *shown = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "The case files are open: cases, profiles, roles, entries, actions, outcomes and bans. Cases are kept indefinitely.\n");
    if (shown->run->caller.role == HOUSE_ROLE_OWNER) {
        put_tables(builder, shown->run);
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
