#include "lib/ds/checkpick/checkpick.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkrule/checkrule.h"

enum { SURE = 1000000 };

typedef enum { MUST_RUN, TRIES, STAYS_OUT } turn;

static const uint64_t random_spacing = 0x9e3779b97f4a7c15u;
static const uint64_t scramble_first = 0xbf58476d1ce4e5b9u;
static const uint64_t scramble_second = 0x94d049bb133111ebu;

static uint64_t scramble(uint64_t value) {
    value ^= value >> 30;
    value *= scramble_first;
    value ^= value >> 27;
    value *= scramble_second;
    return value ^ (value >> 31);
}

static bool is_drawn(const checkpick_check *check, uint64_t random) {
    uint64_t mixed = scramble(scramble(random + random_spacing) + check->number);
    return mixed % CHECKRULE_EVERY_EDIT < check->share;
}

static checkpick_reason judge(const checkpick_check *check, uint64_t random) {
    if (check->state == CHECKRULE_REMOVED) return CHECKPICK_REMOVED;
    if (check->is_protected) return CHECKPICK_ALWAYS;
    if (check->state == CHECKRULE_TRIAL) return CHECKPICK_TRIAL;
    if (check->state != CHECKRULE_DRAWN) return CHECKPICK_ALWAYS;
    return is_drawn(check, random) ? CHECKPICK_DRAWN : CHECKPICK_NOT_DRAWN;
}

static turn turn_of(checkpick_reason reason) {
    if (reason == CHECKPICK_ALWAYS || reason == CHECKPICK_DRAWN) return MUST_RUN;
    return reason == CHECKPICK_TRIAL ? TRIES : STAYS_OUT;
}

static uint64_t says_beside(const checkpick_check *check, const checkpick_check *other) {
    uint64_t chance = check->chance == 0 || check->chance > SURE ? SURE : check->chance;
    if (check->expected_ms == 0) return 0;
    return other->expected_ms == 0 ? chance : chance * other->expected_ms;
}

static bool goes_before(const checkpick_check *checks, checkpick_pick left, checkpick_pick right) {
    const checkpick_check *one = &checks[left.row];
    const checkpick_check *other = &checks[right.row];
    uint64_t one_says = says_beside(one, other);
    uint64_t other_says = says_beside(other, one);
    if (turn_of(left.reason) != turn_of(right.reason)) return turn_of(left.reason) < turn_of(right.reason);
    if (one_says != other_says) return one_says > other_says;
    if (one->number != other->number) return one->number < other->number;
    return left.row < right.row;
}

static void swap(checkpick_pick *left, checkpick_pick *right) {
    checkpick_pick kept = *left;
    *left = *right;
    *right = kept;
}

static void sink(const checkpick_check *checks, checkpick_pick *picks, uint32_t place, uint32_t count) {
    while (place * 2 + 1 < count) {
        uint32_t child = place * 2 + 1;
        if (child + 1 < count && goes_before(checks, picks[child], picks[child + 1])) child++;
        if (!goes_before(checks, picks[place], picks[child])) return;
        swap(&picks[place], &picks[child]);
        place = child;
    }
}

static void put_in_order(const checkpick_question *question, checkpick_pick *picks) {
    for (uint32_t start = question->count / 2; start > 0; start--) sink(question->checks, picks, start - 1, question->count);
    for (uint32_t end = question->count; end > 1; end--) {
        swap(&picks[0], &picks[end - 1]);
        sink(question->checks, picks, 0, end - 1);
    }
}

static void judge_all(const checkpick_question *question, checkpick_answer *answer) {
    for (uint32_t row = 0; row < question->count; row++) {
        checkpick_reason reason = judge(&question->checks[row], question->random);
        answer->picks[row] = (checkpick_pick){.row = row, .reason = reason};
        if (turn_of(reason) != MUST_RUN) continue;
        answer->expected_ms += question->checks[row].expected_ms;
        answer->picked++;
    }
    answer->over_budget = answer->expected_ms > question->budget_ms;
}

static void try_trials(const checkpick_question *question, checkpick_answer *answer) {
    for (uint32_t index = answer->picked; index < question->count; index++) {
        checkpick_pick *pick = &answer->picks[index];
        uint32_t expected_ms = question->checks[pick->row].expected_ms;
        if (pick->reason != CHECKPICK_TRIAL) return;
        if (expected_ms == 0 || answer->expected_ms + expected_ms > question->budget_ms) {
            pick->reason = CHECKPICK_NO_ROOM;
            continue;
        }
        answer->expected_ms += expected_ms;
        answer->picked++;
    }
}

bool checkpick_choose(const checkpick_question *question, checkpick_answer *answer) {
    answer->expected_ms = 0;
    answer->picked = 0;
    answer->left_out = 0;
    answer->over_budget = false;
    if (question->count > CHECKPICK_MOST) return false;
    judge_all(question, answer);
    put_in_order(question, answer->picks);
    try_trials(question, answer);
    put_in_order(question, answer->picks);
    answer->left_out = question->count - answer->picked;
    return true;
}
