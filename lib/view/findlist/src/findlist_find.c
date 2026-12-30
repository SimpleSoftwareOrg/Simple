#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/findlist/src/findlist_internal.h"

enum { FIND_SHARE = FINDLIST_ROWS_MAX / FINDLIST_LAST,
       FIND_SCORE_MOST = FINDLIST_OTHER_WORD * (FINDLIST_USED_MAX + 1u) + FINDLIST_USED_MAX };

static const findlist_group find_groups[FINDLIST_LAST] = {FINDLIST_DO, FINDLIST_GO_TO, FINDLIST_PANELS, FINDLIST_FOUND};

static void find_put(const findlist_lists *lists, findlist_spot spot, const findlist_answer *answer, findlist_rows *rows) {
    findlist_place place = findlist_at(lists, spot);
    findlist_row row = {.name = place.name, .title = place.title, .note = place.note, .number = spot.number};
    if (rows->count == FINDLIST_ROWS_MAX) {
        rows->left_out++;
        return;
    }
    row.source = find_groups[spot.source];
    row.group = row.source;
    row.grey = answer->right != FINDLIST_YES;
    if (spot.source == FINDLIST_DO) row.keys = lists->actions[spot.number].keys;
    if (row.grey) row.note = answer->reason;
    rows->rows[rows->count] = row;
    rows->count++;
}

static bool find_there(const findlist_rows *rows, findlist_spot spot) {
    for (uint32_t index = 0; index < rows->count; index++) {
        if (rows->rows[index].source == spot.source && rows->rows[index].number == spot.number) return true;
    }
    return false;
}

static void find_last(const findlist_lists *lists, findlist_rows *rows) {
    for (size_t index = 0; index < lists->used_count && rows->count < FINDLIST_LAST_ROWS; index++) {
        findlist_spot spot;
        if (!findlist_look_up(lists, lists->used[index], &spot) || find_there(rows, spot)) continue;
        findlist_answer answer = findlist_ask(lists, spot);
        if (answer.right != FINDLIST_NO) find_put(lists, spot, &answer, rows);
    }
    for (uint32_t index = 0; index < rows->count; index++) rows->rows[index].group = FINDLIST_LAST;
}

static void find_closed(const findlist_lists *lists, findlist_rows *rows) {
    static const findlist_answer yes = {.right = FINDLIST_YES};
    for (uint32_t number = 0; number < lists->panels.count; number++) {
        findlist_spot spot = {.source = FINDLIST_PANELS, .number = number};
        if (!lists->panels.rows[number].open && !find_there(rows, spot)) find_put(lists, spot, &yes, rows);
    }
}

static uint32_t find_used(const findlist_lists *lists, uint32_t source, core_str_t name) {
    uint32_t index = 0;
    while (index < lists->used_count && !findlist_is_key(lists->used[index], source, name)) index++;
    return index;
}

static uint32_t find_score(const findlist_lists *lists, findlist_asked *asked, findlist_spot spot) {
    findlist_place place = findlist_at(lists, spot);
    if (spot.source == FINDLIST_FOUND) return 1;
    uint32_t match = findlist_matches(asked, place.title, place.words);
    if (match == FINDLIST_NO_MATCH) return 0;
    return match * (FINDLIST_USED_MAX + 1u) + find_used(lists, spot.source, place.name);
}

static uint32_t find_judge(const findlist_lists *lists, uint32_t source, findlist_room *room) {
    uint32_t shown = 0;
    for (uint32_t number = 0; number < findlist_count(lists, source); number++) {
        findlist_spot spot = {.source = source, .number = number};
        uint32_t score = find_score(lists, &room->asked, spot);
        if (score != 0 && source == FINDLIST_DO) {
            room->answers[number] = findlist_ask(lists, spot);
            if (room->answers[number].right == FINDLIST_NO) score = 0;
        }
        room->scores[source][number] = core_at_most_u8(score, FIND_SCORE_MOST);
        shown += score != 0 ? 1u : 0u;
    }
    return shown;
}

static void find_take(const findlist_lists *lists, uint32_t source, findlist_room *room, findlist_rows *rows) {
    static const findlist_answer yes = {.right = FINDLIST_YES};
    const uint8_t *scores = room->scores[source];
    findlist_spot best = {.source = source, .number = FINDLIST_ACTIONS_MAX};
    for (uint32_t number = 0; number < findlist_count(lists, source); number++) {
        if (scores[number] == 0) continue;
        if (best.number == FINDLIST_ACTIONS_MAX || scores[number] < scores[best.number]) best.number = number;
    }
    if (best.number == FINDLIST_ACTIONS_MAX) return;
    find_put(lists, best, source == FINDLIST_DO ? &room->answers[best.number] : &yes, rows);
    room->scores[source][best.number] = 0;
}

static uint32_t find_smaller(uint32_t left, uint32_t right) { return left < right ? left : right; }

static void find_typed(const findlist_lists *lists, findlist_room *room, findlist_rows *rows) {
    uint32_t shown[FINDLIST_LAST];
    uint32_t left = FINDLIST_ROWS_MAX;
    for (uint32_t source = 0; source < FINDLIST_LAST; source++) {
        shown[source] = find_judge(lists, source, room);
        left -= find_smaller(shown[source], FIND_SHARE);
    }
    for (uint32_t source = 0; source < FINDLIST_LAST; source++) {
        uint32_t taken = find_smaller(shown[source], FIND_SHARE);
        uint32_t extra = find_smaller(shown[source] - taken, left);
        left -= extra;
        rows->left_out += shown[source] - taken - extra;
        for (uint32_t index = 0; index < taken + extra; index++) find_take(lists, source, room, rows);
    }
}

bool findlist_find(const findlist_lists *lists, core_str_t typed, findlist_room *room, findlist_rows *rows) {
    findlist_letters letters = findlist_open(typed);
    memset(rows, 0, sizeof *rows);
    if (!findlist_fits(lists)) return false;
    if (findlist_word(&letters)) {
        findlist_ask_for(&room->asked, typed);
        find_typed(lists, room, rows);
    } else {
        find_last(lists, rows);
        find_closed(lists, rows);
    }
    return true;
}
