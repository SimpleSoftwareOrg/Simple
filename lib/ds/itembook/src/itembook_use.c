#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

enum { MINUTE_S = 60 };

static void add(uint64_t *sum, uint64_t more) {
    uint64_t most = UINT64_MAX - 1u;
    if (more == UINT64_MAX) return;
    if (*sum == UINT64_MAX) *sum = 0;
    *sum = more < most - *sum ? *sum + more : most;
}

static void spend(itembook_row *row, const itembook_end *fact) {
    add(&row->used.tokens, fact->tokens);
    add(&row->used.money, fact->money);
    add(&row->used.seconds, fact->seconds == UINT32_MAX ? UINT64_MAX : fact->seconds);
}

static uint64_t rest_of(uint64_t limit, uint64_t used) {
    if (limit == UINT64_MAX || used == UINT64_MAX) return UINT64_MAX;
    return used < limit ? limit - used : 0;
}

static uint64_t seconds_left(const itembook_row *row) {
    if (row->limit_minutes == UINT32_MAX) return UINT64_MAX;
    return rest_of((uint64_t)row->limit_minutes * MINUTE_S, row->used.seconds);
}

static uint64_t smaller(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

static uint32_t minutes_of(uint64_t seconds) {
    uint64_t most = UINT32_MAX - 1u;
    uint64_t minutes;
    if (seconds == UINT64_MAX) return UINT32_MAX;
    minutes = seconds / MINUTE_S + (seconds % MINUTE_S != 0 ? 1u : 0u);
    return (minutes < most ? minutes : most) & UINT32_MAX;
}

static uint32_t tries_left(uint32_t limit, uint32_t count, uint32_t from) {
    uint32_t used = count - from;
    return used < limit ? limit - used : 0;
}

static itembook_question limit_of(const itembook_row *row) {
    if (rest_of(row->limit_tokens, row->used.tokens) == 0) return ITEMBOOK_ASKS_TOKENS;
    return seconds_left(row) == 0 ? ITEMBOOK_ASKS_MINUTES : ITEMBOOK_ASKS_NOTHING;
}

static itembook_question question_of(const itembook_row *row) {
    if (row->tries.work - row->tries.work_from >= ITEMBOOK_WORK_TRIES) return ITEMBOOK_ASKS_WORK_FAULTS;
    if (row->tries.outside - row->tries.outside_from >= ITEMBOOK_OUTSIDE_TRIES) return ITEMBOOK_ASKS_OUTSIDE_FAULTS;
    return limit_of(row);
}

static itembook_row *root_of(const itembook *book, itembook_row *row) {
    while (row->parent != 0) row = &book->rows[row->parent - 1u];
    return row;
}

static bool root_is_empty(const itembook *book, itembook_row *row) {
    return row->parent != 0 && limit_of(root_of(book, row)) != ITEMBOOK_ASKS_NOTHING;
}

static itembook_rc check_held(const itembook *book, uint32_t slot) {
    itembook_rc rc = itembook_check_open(book, slot);
    const itembook_row *row;
    if (rc != ITEMBOOK_APPLIED) return rc;
    row = &book->rows[slot];
    if (row->item.kind == ITEMBOOK_NOTE) return ITEMBOOK_NEVER_READY;
    while (row->parked == 0 && row->parent != 0) row = &book->rows[row->parent - 1u];
    return row->parked != 0 ? ITEMBOOK_GOAL_PARKED : ITEMBOOK_APPLIED;
}

static uint32_t place_of_step(const itembook_state *state, const itembook_key *step) {
    uint32_t place = 0;
    while (place < state->step_count && !itembook_same_key(&state->steps[place].step, step)) place++;
    return place;
}

static void forget_step(itembook_state *state, uint32_t place) {
    uint32_t last = --state->step_count;
    state->steps[place] = state->steps[last];
    state->steps[last] = (itembook_running){0};
}

itembook_rc itembook_may_start(const itembook *book, const itembook_key *item) {
    uint32_t slot = itembook_slot_of(book, item);
    itembook_rc rc = check_held(book, slot);
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (root_is_empty(book, &book->rows[slot])) return ITEMBOOK_ROOT_EMPTY;
    return question_of(&book->rows[slot]) == ITEMBOOK_ASKS_NOTHING ? ITEMBOOK_APPLIED : ITEMBOOK_IS_STUCK;
}

itembook_question itembook_asks(const itembook *book, const itembook_key *item) {
    uint32_t slot = itembook_slot_of(book, item);
    if (check_held(book, slot) != ITEMBOOK_APPLIED || root_is_empty(book, &book->rows[slot])) return ITEMBOOK_ASKS_NOTHING;
    return question_of(&book->rows[slot]);
}

itembook_rc itembook_step_started(const itembook *book, const itembook_begin *fact) {
    itembook_state *state = book->state;
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_rc rc;
    if (fact->step.seq == 0) return ITEMBOOK_NO_KEY;
    rc = itembook_may_start(book, &fact->item);
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (place_of_step(state, &fact->step) != state->step_count) return ITEMBOOK_STEP_KNOWN;
    if (state->step_count == ITEMBOOK_STEPS_MOST) return ITEMBOOK_STEPS_FULL;
    state->steps[state->step_count] = (itembook_running){.step = fact->step, .slot = slot};
    state->step_count++;
    return ITEMBOOK_APPLIED;
}

static void record_end(const itembook *book, itembook_row *row, const itembook_end *fact) {
    spend(row, fact);
    if (row->parent != 0) spend(root_of(book, row), fact);
    if (fact->costs == ITEMBOOK_FAULT_OF_THE_WORK) row->tries.work++;
    if (fact->costs == ITEMBOOK_FAULT_FROM_OUTSIDE) row->tries.outside++;
}

itembook_rc itembook_step_ended(const itembook *book, const itembook_end *fact) {
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_rc rc = itembook_check_open(book, slot);
    uint32_t place;
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (fact->costs > ITEMBOOK_FAULT_FROM_OUTSIDE) return ITEMBOOK_UNKNOWN_VALUE;
    place = place_of_step(book->state, &fact->step);
    if (place == book->state->step_count || book->state->steps[place].slot != slot) return ITEMBOOK_STEP_NOT_OPEN;
    record_end(book, &book->rows[slot], fact);
    forget_step(book->state, place);
    return ITEMBOOK_APPLIED;
}

itembook_rc itembook_limited(const itembook *book, const itembook_limit *fact) {
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_rc rc = itembook_check_open(book, slot);
    itembook_row *row;
    if (rc != ITEMBOOK_APPLIED) return rc;
    row = &book->rows[slot];
    if (row->item.kind == ITEMBOOK_NOTE) return ITEMBOOK_NEVER_READY;
    row->limit_tokens = fact->tokens;
    row->limit_money = fact->money;
    row->limit_minutes = fact->minutes;
    return ITEMBOOK_APPLIED;
}

itembook_rc itembook_goes_on(const itembook *book, const itembook_key *item) {
    uint32_t slot = itembook_slot_of(book, item);
    itembook_rc rc = itembook_check_open(book, slot);
    itembook_row *row;
    itembook_question question;
    if (rc != ITEMBOOK_APPLIED) return rc;
    row = &book->rows[slot];
    question = question_of(row);
    if (question != ITEMBOOK_ASKS_WORK_FAULTS && question != ITEMBOOK_ASKS_OUTSIDE_FAULTS) return ITEMBOOK_NOTHING_TO_ASK;
    row->tries.work_from = row->tries.work;
    row->tries.outside_from = row->tries.outside;
    return ITEMBOOK_APPLIED;
}

itembook_room itembook_left(const itembook *book, const itembook_key *item) {
    uint32_t slot = itembook_slot_of(book, item);
    itembook_row *row;
    itembook_row *root;
    if (slot == ITEMBOOK_NONE) return (itembook_room){0};
    row = &book->rows[slot];
    root = root_of(book, row);
    return (itembook_room){
        .tokens = smaller(rest_of(row->limit_tokens, row->used.tokens), rest_of(root->limit_tokens, root->used.tokens)),
        .money = smaller(rest_of(row->limit_money, row->used.money), rest_of(root->limit_money, root->used.money)),
        .minutes = minutes_of(smaller(seconds_left(row), seconds_left(root))),
        .work_tries = tries_left(ITEMBOOK_WORK_TRIES, row->tries.work, row->tries.work_from),
        .outside_tries = tries_left(ITEMBOOK_OUTSIDE_TRIES, row->tries.outside, row->tries.outside_from),
    };
}

void itembook_no_limit(itembook_row *row) {
    row->limit_tokens = UINT64_MAX;
    row->limit_money = UINT64_MAX;
    row->used.money = UINT64_MAX;
    row->limit_minutes = UINT32_MAX;
}

void itembook_end_work(const itembook *book, uint32_t slot) {
    itembook_state *state = book->state;
    uint32_t place = state->step_count;
    if (book->rows[slot].item.kind == ITEMBOOK_GOAL && book->rows[slot].parked == 0) state->goals--;
    while (place > 0) {
        place--;
        if (state->steps[place].slot == slot) forget_step(state, place);
    }
}
