#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { BANS_KEYS = 1 };

static const char *const bans_keys[BANS_KEYS] = {"offset"};

typedef struct bans_shown {
    const cases_ask_run *run;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
} bans_shown;

static bool kept(const cases_ask_run *run, const cases_file_outcome *outcome) {
    const cases_keep_case *found = cases_keep_find(run->facts.book, outcome->case_id);
    const cases_file_profile *profile = cases_file_profile_of(run->facts.people, outcome->profile);
    return found != NULL && found->erased == 0u && profile != NULL && profile->erased == 0u;
}

static bool active(const cases_ask_run *run, const cases_file_outcome *outcome) {
    if (!cases_file_ban_holds(outcome) || outcome->ban_from > run->tonight || outcome->ban_to < run->tonight) return false;
    return kept(run, outcome);
}

static void put_ban(rows *builder, const bans_shown *list, const cases_file_outcome *outcome) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "- ");
    cases_ask_put_alias(builder, list->run, outcome->profile);
    rows_literal(builder, ": banned until the night of ");
    cases_words_put_day(builder, outcome->ban_to);
    rows_literal(builder, ", included, from ");
    cases_ask_put_series(builder, outcome);
    rows_literal(builder, "\n");
}

static void put_tail(rows *builder, const bans_shown *list) {
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, list->total == 0u ? "No bans are active on the night of " : "Active bans on the night of ");
    cases_words_put_day(builder, list->run->tonight);
    if (list->total == 0u) {
        rows_literal(builder, ".\n");
        return;
    }
    rows_literal(builder, ": ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->total);
    if (list->offset + list->shown < list->total) {
        rows_literal(builder, "; ask list_case_bans with offset ");
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, list->offset + list->shown);
        rows_literal(builder, " for more");
    }
    rows_literal(builder, ".\n");
}

static void fill_bans(rows *builder, const void *subject) {
    const bans_shown *list = subject;
    const cases_actions *actions = list->run->facts.actions;
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_outcome *outcome = &actions->outcomes[index];
        if (!active(list->run, outcome)) continue;
        seen++;
        if (seen > list->offset && seen <= list->offset + list->shown) put_ban(builder, list, outcome);
    }
    put_tail(builder, list);
}

static void count_bans(bans_shown *list) {
    const cases_actions *actions = list->run->facts.actions;
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    for (uint32_t index = 0; index < count; index++) {
        if (active(list->run, &actions->outcomes[index])) list->total++;
    }
    if (list->total > list->offset) list->shown = list->total - list->offset;
    if (list->shown > CASES_ASK_LIST_PAGE) list->shown = CASES_ASK_LIST_PAGE;
}

void cases_ask_bans(const cases_ask_run *run) {
    bans_shown list = {.run = run};
    rows_reply reply = {.fill = fill_bans, .subject = &list};
    cases_ask_known(run, bans_keys, BANS_KEYS);
    (void)cases_words_offset(run->reader, &list.offset);
    if (cases_ask_allowed(run, HOUSE_CASE_BANS)) count_bans(&list);
    if (cases_ask_refused(run)) return;
    run->seen->items = list.shown & UINT16_MAX;
    cases_ask_reply(run, &reply);
}
