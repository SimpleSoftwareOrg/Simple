#include "lib/view/findlist/src/findlist_internal.h"

static const char *const lists_words[FINDLIST_LAST] = {
    [FINDLIST_DO] = "do", [FINDLIST_GO_TO] = "go", [FINDLIST_PANELS] = "panel", [FINDLIST_FOUND] = "found"};

static const findlist_places *lists_places(const findlist_lists *lists, uint32_t source) {
    if (source == FINDLIST_GO_TO) return &lists->screens;
    return source == FINDLIST_PANELS ? &lists->panels : &lists->found;
}

bool findlist_fits(const findlist_lists *lists) {
    if (lists->action_count > FINDLIST_ACTIONS_MAX || lists->used_count > FINDLIST_USED_MAX) return false;
    if (lists->screens.count > FINDLIST_SCREENS_MAX || lists->panels.count > FINDLIST_PANELS_MAX) return false;
    return lists->found.count <= FINDLIST_FOUND_MAX;
}

size_t findlist_count(const findlist_lists *lists, uint32_t source) {
    return source == FINDLIST_DO ? lists->action_count : lists_places(lists, source)->count;
}

findlist_place findlist_at(const findlist_lists *lists, findlist_spot spot) {
    if (spot.source != FINDLIST_DO) return lists_places(lists, spot.source)->rows[spot.number];
    const findlist_action *action = &lists->actions[spot.number];
    return (findlist_place){.name = action->name, .title = action->title, .words = action->words};
}

findlist_answer findlist_ask(const findlist_lists *lists, findlist_spot spot) {
    if (spot.source != FINDLIST_DO) return (findlist_answer){.right = FINDLIST_YES};
    if (lists->may == NULL) return (findlist_answer){.right = FINDLIST_NO};
    findlist_answer answer = lists->may(lists->person, &lists->actions[spot.number]);
    if (answer.right != FINDLIST_YES && answer.right != FINDLIST_NOT_NOW) answer.right = FINDLIST_NO;
    return answer;
}

bool findlist_is_key(core_str_t key, uint32_t source, core_str_t name) {
    core_str_t word;
    core_str_t rest;
    if (!core_str_split_once(key, core_str_from_cstr(" "), &word, &rest)) return false;
    return name.len != 0 && core_str_eq(rest, name) && core_str_eq(word, core_str_from_cstr(lists_words[source]));
}

bool findlist_look_up(const findlist_lists *lists, core_str_t key, findlist_spot *spot) {
    uint32_t hits = 0;
    for (uint32_t source = 0; source < FINDLIST_LAST; source++) {
        for (uint32_t number = 0; number < findlist_count(lists, source); number++) {
            findlist_spot here = {.source = source, .number = number};
            if (!findlist_is_key(key, source, findlist_at(lists, here).name)) continue;
            *spot = here;
            hits++;
        }
    }
    return hits == 1;
}

void findlist_key(const findlist_row *row, core_buf_t *key) {
    core_buf_put_str(key, core_str_from_cstr(row->source < FINDLIST_LAST ? lists_words[row->source] : ""));
    core_buf_put_char(key, ' ');
    core_buf_put_str(key, row->name);
}
