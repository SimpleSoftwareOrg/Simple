#include "lib/view/rowspanel/src/rowspanel_internal.h"

enum { LOOKS_ASKS, LOOKS_BROKEN, LOOKS_RUNS, LOOKS_REST, LOOKS_GROUPS };

static const rowspanel_look looks_states[ROWSPANEL_STATES] = {
    [ROWSPANEL_CALM] = {.sign = NULL, .tone = "", .group = LOOKS_REST, .needs_word = false},
    [ROWSPANEL_ASKS] = {.sign = "question", .tone = "warning", .group = LOOKS_ASKS, .needs_word = true},
    [ROWSPANEL_REVIEW] = {.sign = "review", .tone = "warning", .group = LOOKS_ASKS, .needs_word = true},
    [ROWSPANEL_BROKEN] = {.sign = "failed", .tone = "error", .group = LOOKS_BROKEN, .needs_word = true},
    [ROWSPANEL_STUCK] = {.sign = "stuck", .tone = "error", .group = LOOKS_BROKEN, .needs_word = true},
    [ROWSPANEL_RUNS] = {.sign = NULL, .tone = "accent", .group = LOOKS_RUNS, .needs_word = true},
    [ROWSPANEL_WAITS] = {.sign = "waiting", .tone = "quiet", .group = LOOKS_REST, .needs_word = true},
    [ROWSPANEL_DONE] = {.sign = "done", .tone = "success", .group = LOOKS_REST, .needs_word = true},
    [ROWSPANEL_UNKNOWN] = {.sign = "info", .tone = "warning", .group = LOOKS_BROKEN, .needs_word = true},
};

static const rowspanel_look looks_old = {.sign = "info", .tone = "quiet", .group = LOOKS_REST, .needs_word = false};

static const char *const looks_things[] = {
    [ROWSPANEL_ITEM] = "item",
    [ROWSPANEL_MACHINE] = "machine",
    [ROWSPANEL_ACCOUNT] = "account",
    [ROWSPANEL_FOLDER] = "folder",
};

rowspanel_look rowspanel_look_of(const rowspanel_list *list, rowspanel_state state) {
    rowspanel_look look = looks_states[state];
    if (look.sign == NULL) look.sign = looks_things[list->thing];
    return look;
}

rowspanel_look rowspanel_row_look(const rowspanel_work *work, const rowspanel_row *row) {
    rowspanel_look look = rowspanel_look_of(work->list, row->state);
    return work->old && look.group >= LOOKS_RUNS ? looks_old : look;
}

rowspanel_look rowspanel_head_look(const rowspanel_work *work) {
    const rowspanel_list *list = work->list;
    rowspanel_look first = rowspanel_look_of(list, ROWSPANEL_CALM);
    if (work->old) return rowspanel_look_of(list, ROWSPANEL_UNKNOWN);
    if (work->shown == 0) return first;
    first = rowspanel_look_of(list, list->rows[work->room->picked[0]].state);
    return first.group < LOOKS_RUNS ? first : rowspanel_look_of(list, ROWSPANEL_CALM);
}

bool rowspanel_is_old(const rowspanel_news *news) {
    uint64_t away = news->now > news->heard ? news->now - news->heard : news->heard - news->now;
    return news->heard == 0 || away > news->good_for;
}

static uint32_t looks_group(const rowspanel_row *row) {
    return looks_states[row->state].group;
}

uint32_t rowspanel_pick(const rowspanel_list *list, uint32_t *picked) {
    uint32_t count = 0;
    for (uint32_t group = 0; group < LOOKS_GROUPS; group++) {
        for (uint32_t row = 0; row < list->row_count && count < ROWSPANEL_ROWS_MAX; row++) {
            if (looks_group(&list->rows[row]) == group) {
                picked[count] = row;
                count++;
            }
        }
    }
    return count;
}
