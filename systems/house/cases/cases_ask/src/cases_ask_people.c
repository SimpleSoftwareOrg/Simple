#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { PEOPLE_KEYS = 1 };

static const char *const people_keys[PEOPLE_KEYS] = {"offset"};

typedef struct people_shown {
    const cases_ask_run *run;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
    uint32_t next;
} people_shown;

static bool listed(const cases_ask_run *run, const cases_file_profile *found) {
    return found->erased == 0u && cases_ask_may_see_profile(run, found);
}

static void put_row(rows *builder, const people_shown *list, const cases_file_profile *found) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "- profile ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, found->profile);
    rows_literal(builder, ": ");
    cases_ask_put_alias(builder, list->run, found->profile);
    rows_literal(builder, " (cases: ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, cases_file_profile_links(list->run->facts.people, found->profile));
    rows_literal(builder, ")\n");
}

static void put_tail(rows *builder, const people_shown *list) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    if (list->total == 0u) rows_literal(builder, "No profiles that you may see.\n");
    if (list->total == 0u) return;
    rows_literal(builder, "Showing ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->shown);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->total);
    rows_literal(builder, " profiles that you may see");
    if (list->next != 0u) {
        rows_literal(builder, "; ask list_case_people with offset ");
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->next);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
}

static void fill_people(rows *builder, const void *subject) {
    const people_shown *list = subject;
    const cases_people *people = list->run->facts.people;
    uint32_t count = cases_file_bounded(people->count, CASES_FILE_PROFILES);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_profile *found = &people->profiles[index];
        if (!listed(list->run, found)) continue;
        seen++;
        if (seen > list->offset && seen <= list->offset + list->shown) put_row(builder, list, found);
    }
    put_tail(builder, list);
}

static void count_rows(people_shown *list) {
    const cases_people *people = list->run->facts.people;
    uint32_t count = cases_file_bounded(people->count, CASES_FILE_PROFILES);
    for (uint32_t index = 0; index < count; index++) {
        if (listed(list->run, &people->profiles[index])) list->total++;
    }
    if (list->total > list->offset) list->shown = list->total - list->offset;
    if (list->shown > CASES_ASK_LIST_PAGE) list->shown = CASES_ASK_LIST_PAGE;
    if (list->offset + list->shown < list->total) list->next = list->offset + list->shown;
}

void cases_ask_people(const cases_ask_run *run) {
    people_shown list = {.run = run};
    rows_reply reply = {.fill = fill_people, .subject = &list};
    cases_ask_known(run, people_keys, PEOPLE_KEYS);
    (void)cases_words_offset(run->reader, &list.offset);
    if (cases_ask_allowed(run, HOUSE_CASE_PEOPLE)) count_rows(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = list.shown & UINT16_MAX;
    cases_ask_reply(run, &reply);
}

void cases_ask_put_alias(rows *builder, const cases_ask_run *run, uint32_t profile) {
    cases_file_person_texts texts;
    const cases_file_profile *found = cases_file_profile_of(run->facts.people, profile);
    if (found != NULL && cases_file_person_texts_of(run->facts.people, found, &texts)) {
        cases_words_put_plain(builder, texts.alias);
        return;
    }
    rows_literal(builder, "profile ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, profile);
}
