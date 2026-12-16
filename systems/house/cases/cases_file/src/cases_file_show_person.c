#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"

static void put_case_line(rows *builder, const cases_file_show_person *shown, const cases_file_link *link) {
    rows_literal(builder, "\n- case ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, link->case_id);
    rows_literal(builder, ": ");
    cases_file_show_put_part(builder, shown->actions, link, false);
}

static void put_cases(rows *builder, const cases_file_show_person *shown) {
    const cases_people *people = shown->viewer->people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    bool listed = false;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "Cases:");
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_link *link = &people->links[index];
        if (link->profile != shown->found->profile || !cases_file_may_see_case(shown->viewer, link->case_id)) continue;
        listed = true;
        put_case_line(builder, shown, link);
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

void cases_file_show_fill_person(rows *builder, const void *subject) {
    const cases_file_show_person *shown = subject;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "Profile ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, shown->found->profile);
    rows_literal(builder, ": ");
    cases_words_put_plain(builder, shown->texts.alias);
    rows_literal(builder, "\n");
    if (shown->texts.description.len > 0u) rows_text(builder, CASES_WORDS_KEY_TEXT, shown->texts.description);
    if (shown->texts.description.len > 0u) rows_literal(builder, "\n");
    if (shown->viewer->caller->role == HOUSE_ROLE_OWNER && shown->texts.contacts.len > 0u) {
        rows_literal(builder, "Contacts: ");
        rows_text(builder, CASES_WORDS_KEY_TEXT, shown->texts.contacts);
        rows_literal(builder, "\n");
    }
    put_cases(builder, shown);
}

static void put_row(rows *builder, const cases_file_show_people *list, const cases_file_profile *found) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "- profile ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, found->profile);
    rows_literal(builder, ": ");
    cases_file_show_put_alias(builder, list->viewer->people, found->profile);
    rows_literal(builder, " (cases: ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, cases_file_profile_cases(list->viewer, found->profile));
    rows_literal(builder, ")\n");
}

static void put_tail(rows *builder, const cases_file_show_people *list) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    if (list->total == 0u) rows_literal(builder, "No profiles that you may see.\n");
    if (list->total == 0u) return;
    rows_literal(builder, "Showing ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->shown);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->total);
    rows_literal(builder, " profiles that you may see");
    if (list->next != 0u) {
        rows_literal(builder, "; ask list_case_people with offset ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->next);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
}

void cases_file_show_fill_people(rows *builder, const void *subject) {
    const cases_file_show_people *list = subject;
    const cases_people *people = list->viewer->people;
    uint32_t count = cases_file_bounded(people->count, CASES_FILE_PROFILES);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_profile *found = &people->profiles[index];
        if (!cases_file_may_see_profile(list->viewer, found)) continue;
        seen++;
        if (seen > list->offset && seen <= list->offset + list->shown) put_row(builder, list, found);
    }
    put_tail(builder, list);
}

void cases_file_show_count_people(cases_file_show_people *list) {
    const cases_people *people = list->viewer->people;
    uint32_t count = cases_file_bounded(people->count, CASES_FILE_PROFILES);
    for (uint32_t index = 0; index < count; index++) {
        if (cases_file_may_see_profile(list->viewer, &people->profiles[index])) list->total++;
    }
    if (list->total > list->offset) list->shown = list->total - list->offset;
    if (list->shown > CASES_WORDS_PAGE) list->shown = CASES_WORDS_PAGE;
    if (list->offset + list->shown < list->total) list->next = list->offset + list->shown;
}
