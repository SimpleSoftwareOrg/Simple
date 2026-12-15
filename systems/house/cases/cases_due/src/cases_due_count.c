#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_due/src/cases_due_glue.h"

static bool case_kept(const cases_due_world *world, uint32_t case_id) {
    const cases_keep_case *found = cases_keep_find(world->book, case_id);
    return found != NULL && found->erased == 0u;
}

static bool profile_kept(const cases_due_world *world, uint32_t profile) {
    const cases_file_profile *found = cases_file_profile_of(world->people, profile);
    return found != NULL && found->erased == 0u;
}

typedef struct due_window {
    int32_t from;
    int32_t until;
} due_window;

static bool within(int32_t day, const due_window *window) {
    return day > window->from && day <= window->until;
}

static uint32_t due_actions(const cases_due_world *world, const due_window *window) {
    const cases_actions *actions = world->actions;
    uint32_t count = cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS);
    uint32_t due = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_action *action = &actions->actions[index];
        if (action->done != 0u || action->due == 0 || !within(action->due, window)) continue;
        if (case_kept(world, action->case_id)) due++;
    }
    return due;
}

static void count_ban(const cases_due_world *world, const cases_file_outcome *outcome, const due_window *window,
                      cases_due_counts *counts) {
    bool starts = within(outcome->ban_from, window);
    bool ends = within(outcome->ban_to + 1, window);
    if (!starts && !ends) return;
    if (!case_kept(world, outcome->case_id) || !profile_kept(world, outcome->profile)) return;
    if (starts) counts->starts++;
    if (ends) counts->ends++;
}

cases_due_counts cases_due_count(const cases_due_world *world, cases_due_dates from, cases_due_dates now) {
    const cases_actions *actions = world->actions;
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    due_window days = {.from = from.day, .until = now.day};
    due_window nights = {.from = from.night, .until = now.night};
    cases_due_counts counts = {.due = due_actions(world, &days)};
    for (uint32_t index = 0; index < count; index++) {
        if (cases_file_ban_holds(&actions->outcomes[index])) count_ban(world, &actions->outcomes[index], &nights, &counts);
    }
    return counts;
}
