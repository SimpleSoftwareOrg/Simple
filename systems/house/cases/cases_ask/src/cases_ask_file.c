#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

typedef struct file_shown {
    const cases_ask_run *run;
    const cases_keep_case *found;
} file_shown;

static bool budgeted(rows *builder, const rows *mark) {
    if (rows_shown(builder) <= CASES_ASK_PAGE_BYTES - CASES_ASK_PAGE_SLACK) return true;
    rows_restore(builder, mark);
    rows_literal(builder, "\n- and more");
    return false;
}

static void put_authority(rows *builder, const cases_actions *actions, const cases_file_outcome *outcome) {
    core_str_t text = cases_file_outcome_text(actions, outcome);
    if (text.len == 0u || text.len != (size_t)outcome->authority_bytes + outcome->reference_bytes) return;
    rows_literal(builder, " (");
    cases_words_put_plain(builder, (core_str_t){text.ptr, outcome->authority_bytes});
    if (outcome->authority_bytes > 0u && outcome->reference_bytes > 0u) rows_literal(builder, ", ");
    cases_words_put_plain(builder, (core_str_t){text.ptr + outcome->authority_bytes, outcome->reference_bytes});
    rows_literal(builder, ")");
}

static void put_person(rows *builder, const file_shown *shown, const cases_file_link *link) {
    const cases_actions *actions = shown->run->facts.actions;
    const cases_file_outcome *outcome = cases_file_outcome_of(actions, link->case_id, link->profile);
    rows_literal(builder, "\n- ");
    cases_ask_put_alias(builder, shown->run, link->profile);
    rows_literal(builder, " (profile ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, link->profile);
    rows_literal(builder, "): ");
    cases_ask_put_role(builder, link->role);
    if (outcome == NULL) return;
    rows_literal(builder, "; outcome: ");
    cases_ask_put_outcome(builder, outcome);
    put_authority(builder, actions, outcome);
}

static void put_people(rows *builder, const file_shown *shown) {
    const cases_people *people = shown->run->facts.people;
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    bool listed = false;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "People:");
    for (uint32_t index = 0; index < count; index++) {
        rows mark = *builder;
        if (people->links[index].case_id != shown->found->case_id) continue;
        listed = true;
        put_person(builder, shown, &people->links[index]);
        if (!budgeted(builder, &mark)) break;
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

static void put_related(rows *builder, const file_shown *shown) {
    const cases_people *people = shown->run->facts.people;
    uint32_t count = cases_file_bounded(people->pair_count, CASES_FILE_PAIRS);
    uint32_t case_id = shown->found->case_id;
    bool listed = false;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Related cases:");
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_pair *pair = &people->pairs[index];
        uint32_t other = pair->case_id == case_id ? pair->other : pair->case_id;
        if ((pair->case_id != case_id && pair->other != case_id) || !cases_ask_may_see_id(shown->run, other)) continue;
        rows_literal(builder, listed ? ", " : " ");
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, other);
        listed = true;
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

static void put_action(rows *builder, const file_shown *shown, const cases_file_action *action) {
    const cases_actions *actions = shown->run->facts.actions;
    rows_literal(builder, "\n- ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, action->action);
    rows_literal(builder, ". ");
    cases_words_put_plain(builder, cases_file_action_what(actions, action));
    if (action->due != 0) rows_literal(builder, "; due ");
    if (action->due != 0) cases_words_put_day(builder, action->due);
    if (action->assignee != 0u) rows_literal(builder, "; for ");
    if (action->assignee != 0u) cases_words_put_name(builder, shown->run->facts.roles, action->assignee);
    rows_literal(builder, action->done != 0u ? "; done" : "; open");
    if (action->result_bytes == 0u) return;
    rows_literal(builder, ": ");
    cases_words_put_plain(builder, cases_file_action_result(actions, action));
}

static void put_actions(rows *builder, const file_shown *shown) {
    const cases_actions *actions = shown->run->facts.actions;
    uint32_t count = cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS);
    bool listed = false;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Actions:");
    for (uint32_t index = 0; index < count; index++) {
        rows mark = *builder;
        if (actions->actions[index].case_id != shown->found->case_id) continue;
        listed = true;
        put_action(builder, shown, &actions->actions[index]);
        if (!budgeted(builder, &mark)) break;
    }
    rows_literal(builder, listed ? "\n" : " none\n");
}

void cases_ask_put_file(rows *builder, const cases_ask_run *run, const cases_keep_case *found) {
    file_shown shown = {.run = run, .found = found};
    put_people(builder, &shown);
    put_related(builder, &shown);
    put_actions(builder, &shown);
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Entries: ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, cases_file_entry_count(run->facts.entries, found->case_id));
    rows_literal(builder, "; list_case_entries shows them.\n");
}
