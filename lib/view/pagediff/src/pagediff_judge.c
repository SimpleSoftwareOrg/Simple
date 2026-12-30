#include <string.h>

#include "lib/view/pagediff/src/pagediff_internal.h"

enum { WEIGHTS_ALL = 3 };

typedef struct judge_run {
    pagediff_room *room;
    pagediff_answer *answer;
    uint32_t weights;
} judge_run;

static bool judge_ask_ok(const pagediff_ask *ask, const pagediff_room *room, pagediff_answer *answer) {
    if (answer == NULL) return false;
    memset(answer, 0, sizeof *answer);
    if (ask == NULL || room == NULL || ask->weights == 0 || ask->weights > WEIGHTS_ALL) return false;
    if (ask->loose_count > PAGEDIFF_LOOSE_MOST) return false;
    return ask->loose_count == 0 || ask->loose != NULL;
}

static void judge_copy_states(const pagediff_room *room, pagediff_answer *answer) {
    answer->agreed = room->sides[0].state;
    answer->finished = room->sides[1].state;
    answer->agreed_line = room->sides[0].line;
    answer->finished_line = room->sides[1].line;
}

static bool judge_both_read(const pagediff_room *room) {
    return room->sides[0].state == PAGEDIFF_READ && room->sides[1].state == PAGEDIFF_READ;
}

static uint32_t judge_loose_index(const pagediff_answer *answer, core_str_t name) {
    for (uint32_t index = 0; index < answer->loose_count; index++) {
        if (core_str_eq(answer->loose[index].part, name)) return index;
    }
    return PAGEDIFF_LOOSE_MOST;
}

static void judge_init_loose(const pagediff_ask *ask, const pagediff_side *agreed, pagediff_answer *answer) {
    answer->loose_count = ask->loose_count;
    for (uint32_t index = 0; index < ask->loose_count; index++) {
        bool reached = false;
        for (uint32_t pos = 0; pos < agreed->order_count; pos++) {
            if (core_str_eq(agreed->parts[agreed->order[pos]].name, ask->loose[index])) reached = true;
        }
        answer->loose[index] = (pagediff_loose){.part = ask->loose[index], .is_there = reached};
    }
}

static void judge_note(judge_run *run, pagediff_sort sort, const pagediff_finding *detail) {
    pagediff_weight weight = sort == PAGEDIFF_SETTING ? PAGEDIFF_DETAIL : PAGEDIFF_PROMISE;
    if (sort == PAGEDIFF_WORDS) {
        uint32_t loose = judge_loose_index(run->answer, detail->agreed);
        if (loose < PAGEDIFF_LOOSE_MOST) {
            run->answer->loose[loose].differs = true;
            return;
        }
    }
    run->answer->counts[sort]++;
    if ((run->weights & (uint32_t)weight) == 0) return;
    run->answer->counted++;
    if (run->answer->named < PAGEDIFF_NAMED_MOST) {
        pagediff_finding *slot = &run->answer->findings[run->answer->named++];
        *slot = *detail;
        slot->sort = sort;
        slot->weight = weight;
    }
}

static uint32_t judge_take(const pagediff_side *side, uint32_t *cursor) {
    uint32_t picked = *cursor;
    *cursor = side->values[picked].next;
    return picked;
}

static uint32_t judge_pick(const pagediff_side *agreed, const pagediff_side *finished, uint32_t *left, uint32_t *right) {
    int32_t compared;
    uint32_t picked = 0;
    if (*left == 0) return judge_take(finished, right);
    if (*right == 0) return judge_take(agreed, left);
    compared = pagediff_order(agreed->values[*left].key, finished->values[*right].key);
    if (compared <= 0) picked = judge_take(agreed, left);
    if (compared >= 0) {
        uint32_t other = judge_take(finished, right);
        if (picked == 0) picked = other;
    }
    return picked;
}

static void judge_prop_one(judge_run *run, pagediff_pair *pair) {
    const pagediff_side *agreed = &run->room->sides[0];
    const pagediff_side *finished = &run->room->sides[1];
    if (pagediff_is(pair->key, "id") || pagediff_is(pair->key, "component")) return;
    if (!pagediff_same(pair) && judge_both_read(run->room)) {
        pagediff_finding detail = {
            .agreed = agreed->parts[pair->parts[0]].name,
            .finished = finished->parts[pair->parts[1]].name,
            .property = pair->key,
        };
        judge_note(run, pagediff_sort_of(agreed->parts[pair->parts[0]].row, pair->key), &detail);
    }
}

static void judge_props(judge_run *run, uint32_t agreed_index, uint32_t finished_index) {
    pagediff_side *agreed = &run->room->sides[0];
    pagediff_side *finished = &run->room->sides[1];
    uint32_t left = agreed->values[agreed->parts[agreed_index].value].first;
    uint32_t right = finished->values[finished->parts[finished_index].value].first;
    while ((left != 0 || right != 0) && judge_both_read(run->room)) {
        pagediff_pair pair = {.room = run->room, .parts = {agreed_index, finished_index}};
        uint32_t before[2] = {left, right};
        uint32_t picked = judge_pick(agreed, finished, &left, &right);
        pair.values[0] = left != before[0] ? before[0] : 0;
        pair.values[1] = right != before[1] ? before[1] : 0;
        pair.key = (pair.values[0] == picked ? agreed : finished)->values[picked].key;
        judge_prop_one(run, &pair);
    }
}

static uint32_t judge_next(const pagediff_side *sides, uint32_t which, uint32_t parent, uint32_t from) {
    const pagediff_side *side = &sides[which];
    const pagediff_side *other = &sides[1 - which];
    uint32_t parent_twin = side->parts[parent].twin;
    for (uint32_t pos = from; pos < side->order_count; pos++) {
        const pagediff_part *part = &side->parts[side->order[pos]];
        if (part->parent == parent && part->twin != 0 && other->parts[part->twin].parent == parent_twin) return pos;
    }
    return side->order_count;
}

static void judge_order(judge_run *run, uint32_t agreed_index, uint32_t finished_index) {
    const pagediff_side *sides = run->room->sides;
    uint32_t left = judge_next(sides, 0, agreed_index, 0);
    uint32_t right = judge_next(sides, 1, finished_index, 0);
    while (left < sides[0].order_count && right < sides[1].order_count) {
        uint32_t first = sides[0].order[left];
        uint32_t second = sides[1].order[right];
        if (sides[0].parts[first].twin != second) {
            pagediff_finding detail = {.agreed = sides[0].parts[first].name, .finished = sides[1].parts[second].name};
            judge_note(run, PAGEDIFF_ORDER, &detail);
            return;
        }
        left = judge_next(sides, 0, agreed_index, left + 1);
        right = judge_next(sides, 1, finished_index, right + 1);
    }
}

static void judge_part(judge_run *run, uint32_t agreed_index) {
    const pagediff_side *agreed = &run->room->sides[0];
    const pagediff_side *finished = &run->room->sides[1];
    uint32_t twin = agreed->parts[agreed_index].twin;
    pagediff_finding detail = {.agreed = agreed->parts[agreed_index].name};
    uint32_t parent = agreed->parts[agreed_index].parent;
    if (twin == 0) {
        judge_note(run, PAGEDIFF_MISSING, &detail);
        return;
    }
    detail.finished = finished->parts[twin].name;
    if (agreed->parts[agreed_index].row != finished->parts[twin].row) judge_note(run, PAGEDIFF_KIND, &detail);
    if (parent != 0 && agreed->parts[parent].twin != finished->parts[twin].parent) judge_note(run, PAGEDIFF_PARENT, &detail);
    if (agreed->parts[agreed_index].row == finished->parts[twin].row) judge_props(run, agreed_index, twin);
    if (judge_both_read(run->room)) judge_order(run, agreed_index, twin);
}

static void judge_new(judge_run *run) {
    const pagediff_side *finished = &run->room->sides[1];
    for (uint32_t pos = 0; pos < finished->order_count; pos++) {
        const pagediff_part *part = &finished->parts[finished->order[pos]];
        if (part->twin == 0) {
            pagediff_finding detail = {.finished = part->name};
            judge_note(run, PAGEDIFF_NEW, &detail);
        }
    }
}

static bool judge_reset_failed(pagediff_room *room, pagediff_answer *answer) {
    judge_copy_states(room, answer);
    memset(answer->counts, 0, sizeof answer->counts);
    answer->named = 0;
    answer->counted = 0;
    return false;
}

static bool judge_load_both(const pagediff_ask *ask, pagediff_room *room, pagediff_answer *answer) {
    pagediff_load(room, &room->sides[0], ask->agreed);
    if (room->sides[0].state == PAGEDIFF_READ) pagediff_link(&room->sides[0]);
    pagediff_load(room, &room->sides[1], ask->finished);
    if (room->sides[1].state == PAGEDIFF_READ) pagediff_link(&room->sides[1]);
    judge_copy_states(room, answer);
    return judge_both_read(room);
}

bool pagediff_compare(const pagediff_ask *ask, pagediff_room *room, pagediff_answer *answer) {
    judge_run run;
    if (!judge_ask_ok(ask, room, answer) || !judge_load_both(ask, room, answer)) return false;
    pagediff_match(&room->sides[0], &room->sides[1]);
    judge_init_loose(ask, &room->sides[0], answer);
    run = (judge_run){.room = room, .answer = answer, .weights = ask->weights};
    for (uint32_t pos = 0; pos < room->sides[0].order_count && judge_both_read(room); pos++) {
        judge_part(&run, room->sides[0].order[pos]);
    }
    if (judge_both_read(room)) judge_new(&run);
    if (!judge_both_read(room)) return judge_reset_failed(room, answer);
    answer->equal = answer->counted == 0;
    return answer->equal;
}
