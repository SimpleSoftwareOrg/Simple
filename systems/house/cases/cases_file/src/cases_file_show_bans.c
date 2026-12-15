#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"

static bool kept(const cases_file_show_bans *list, const cases_file_outcome *outcome) {
    const cases_keep_case *found = cases_keep_find(list->book, outcome->case_id);
    const cases_file_profile *profile = cases_file_profile_of(list->people, outcome->profile);
    return found != NULL && found->erased == 0u && profile != NULL && profile->erased == 0u;
}

static bool not_over(const cases_file_show_bans *list, const cases_file_outcome *outcome) {
    return cases_file_ban_holds(outcome) && outcome->ban_to >= list->tonight && kept(list, outcome);
}

static bool active(const cases_file_show_bans *list, const cases_file_outcome *outcome) {
    return outcome->ban_from <= list->tonight && not_over(list, outcome);
}

static void put_ban(rows *builder, const cases_file_show_bans *list, const cases_file_outcome *outcome) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "- ");
    cases_file_show_put_alias(builder, list->people, outcome->profile);
    rows_literal(builder, ": banned until the night of ");
    cases_words_put_day(builder, outcome->ban_to);
    rows_literal(builder, ", included, from ");
    cases_file_show_put_series(builder, outcome);
    rows_literal(builder, "\n");
}

static void put_tail(rows *builder, const cases_file_show_bans *list) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, list->total == 0u ? "No bans are active on the night of " : "Active bans on the night of ");
    cases_words_put_day(builder, list->tonight);
    if (list->total == 0u) {
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, ": ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->total);
    if (list->offset + list->shown < list->total) {
        rows_literal(builder, "; ask list_case_bans with offset ");
        rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, list->offset + list->shown);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
}

void cases_file_show_fill_bans(rows *builder, const void *subject) {
    const cases_file_show_bans *list = subject;
    const cases_actions *actions = list->actions;
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_outcome *outcome = &actions->outcomes[index];
        if (!active(list, outcome)) continue;
        seen++;
        if (seen > list->offset && seen <= list->offset + list->shown) put_ban(builder, list, outcome);
    }
    put_tail(builder, list);
}

void cases_file_show_count_bans(cases_file_show_bans *list) {
    const cases_actions *actions = list->actions;
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    for (uint32_t index = 0; index < count; index++) {
        if (active(list, &actions->outcomes[index])) list->total++;
    }
    if (list->total > list->offset) list->shown = list->total - list->offset;
    if (list->shown > CASES_WORDS_PAGE) list->shown = CASES_WORDS_PAGE;
}

cases_file_ending_bans cases_file_show_ending_bans(const cases_file_show_bans *list, uint32_t case_id, uint32_t profile) {
    const cases_actions *actions = list->actions;
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    cases_file_ending_bans ending = {0};
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_outcome *outcome = &actions->outcomes[index];
        bool wanted = case_id != 0u ? outcome->case_id == case_id : outcome->profile == profile;
        if (!wanted || !not_over(list, outcome)) continue;
        if (ending.count == 0u || outcome->ban_to > ending.last) ending.last = outcome->ban_to;
        ending.count++;
    }
    return ending;
}
