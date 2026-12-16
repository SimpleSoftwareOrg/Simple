#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"

static bool budgeted(rows *builder, const rows *mark) {
    if (rows_shown(builder) <= CASES_FILE_SHOW_ROOM) return true;
    rows_restore(builder, mark);
    rows_literal(builder, "\n- and more");
    return false;
}

static void put_person(rows *builder, const cases_file_show_case *shown, const cases_file_link *link) {
    rows_literal(builder, "\n- ");
    cases_file_show_put_alias(builder, shown->viewer->people, link->profile);
    rows_literal(builder, " (profile ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, link->profile);
    rows_literal(builder, "): ");
    cases_file_show_put_part(builder, shown->actions, link, true);
}

static void put_people(rows *builder, const cases_file_show_case *shown) {
    const cases_people *people = shown->viewer->people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    uint32_t erased = cases_file_erased_links(people, shown->case_id);
    bool listed = erased > 0u;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "People:");
    cases_file_show_put_erased(builder, erased);
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_link *link = &people->links[index];
        rows mark = *builder;
        if (link->case_id != shown->case_id || cases_file_profile_erased(people, link->profile)) continue;
        listed = true;
        put_person(builder, shown, link);
        if (!budgeted(builder, &mark)) break;
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

static void put_related(rows *builder, const cases_file_show_case *shown) {
    const cases_people *people = shown->viewer->people;
    uint32_t count = cases_file_bounded(people->pair_count, CASES_FILE_PAIRS);
    uint32_t case_id = shown->case_id;
    bool listed = false;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "Related cases:");
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_pair *pair = &people->pairs[index];
        uint32_t other = pair->case_id == case_id ? pair->other : pair->case_id;
        if ((pair->case_id != case_id && pair->other != case_id) || !cases_file_may_see_case(shown->viewer, other)) continue;
        rows_literal(builder, listed ? ", " : " ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, other);
        listed = true;
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

static void put_action(rows *builder, const cases_file_show_case *shown, const cases_file_action *action) {
    const cases_actions *actions = shown->actions;
    rows_literal(builder, "\n- ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, action->action);
    rows_literal(builder, ". ");
    cases_words_put_plain(builder, cases_file_action_what(actions, action));
    if (action->due != 0) rows_literal(builder, "; due ");
    if (action->due != 0) cases_words_put_day(builder, action->due);
    if (action->assignee != 0u) rows_literal(builder, "; for ");
    if (action->assignee != 0u) cases_words_put_name(builder, shown->roles, action->assignee);
    rows_literal(builder, action->done != 0u ? "; done" : "; open");
    if (action->result_bytes == 0u) return;
    rows_literal(builder, ": ");
    cases_words_put_plain(builder, cases_file_action_result(actions, action));
}

static void put_actions(rows *builder, const cases_file_show_case *shown) {
    const cases_actions *actions = shown->actions;
    uint32_t count = cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS);
    bool listed = false;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "Actions:");
    for (uint32_t index = 0; index < count; index++) {
        rows mark = *builder;
        if (actions->actions[index].case_id != shown->case_id) continue;
        listed = true;
        put_action(builder, shown, &actions->actions[index]);
        if (!budgeted(builder, &mark)) break;
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

void cases_file_show_put_case(rows *builder, const cases_file_show_case *shown) {
    put_people(builder, shown);
    put_related(builder, shown);
    put_actions(builder, shown);
}
