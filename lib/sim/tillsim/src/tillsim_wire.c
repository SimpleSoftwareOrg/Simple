#include <stddef.h>
#include <string.h>

#include "lib/sim/tillsim/src/tillsim_internal.h"

enum { MOST_FOLLOWING = 3 };
enum { WAY_LEAST_MS = 50, WAY_MOST_MS = 200, SLOW_LEAST_MS = 3000, SLOW_MOST_MS = 9000, LATE_LEAST_MS = 20000, LATE_MOST_MS = 40000,
       AGAIN_LEAST_MS = 1, AGAIN_MOST_MS = 10000 };

void tillsim_init(tillsim *till, uint64_t seed) {
    memset(till, 0, sizeof *till);
    simrng_seed(&till->random, seed);
}

int64_t tillsim_between(tillsim *till, uint32_t least_ms, uint32_t most_ms) {
    return (int64_t)least_ms + (int64_t)simrng_below(&till->random, (uint64_t)most_ms - least_ms + 1);
}

static uint32_t room_taken(const tillsim *till) {
    uint32_t taken = 0;
    for (uint32_t index = 0; index < TILLSIM_WAITING && index < till->waiting_count; index++) {
        taken += till->waiting[index].kind == TILLSIM_ARRIVES ? MOST_FOLLOWING : 1;
    }
    return taken;
}

void tillsim_plan(tillsim *till, const tillsim_event *event) {
    if (till->waiting_count >= TILLSIM_WAITING) return;
    till->waiting[till->waiting_count] = *event;
    till->waiting[till->waiting_count].order = till->orders;
    till->waiting_count++;
    till->orders++;
}

static bool fits_call(uint8_t fault, const tillsim_call *call) {
    if (fault == TILLSIM_CARD_REFUSED) return call->act == TILLSIM_CLOSE && call->way == TILLSIM_CARD;
    return fault == TILLSIM_PRINTS_LATE || fault == TILLSIM_NO_NUMBER ? call->act == TILLSIM_CLOSE : true;
}

static uint8_t pick_fault(tillsim *till, const tillsim_call *call) {
    uint8_t fault = till->next_fault;
    if (fault != TILLSIM_NO_FAULT) {
        if (fault >= TILLSIM_FAULTS || !fits_call(fault, call)) return TILLSIM_NO_FAULT;
        till->next_fault = TILLSIM_NO_FAULT;
        return fault;
    }
    for (fault = TILLSIM_SLOW; fault < TILLSIM_FAULTS; fault++) {
        if (till->one_in[fault] != 0 && fits_call(fault, call) && simrng_below(&till->random, till->one_in[fault]) == 0) return fault;
    }
    return TILLSIM_NO_FAULT;
}

uint32_t tillsim_ask(tillsim *till, int64_t now_ms, const tillsim_call *call) {
    tillsim_event event = {.call = *call, .kind = TILLSIM_ARRIVES};
    tillsim_run(till, now_ms);
    if (call->act == 0 || call->act >= TILLSIM_DOS) return 0;
    if (room_taken(till) + MOST_FOLLOWING > TILLSIM_WAITING) return 0;
    till->calls++;
    event.number = till->calls;
    event.fault = pick_fault(till, call);
    event.due_ms = now_ms + tillsim_between(till, WAY_LEAST_MS, WAY_MOST_MS);
    till->counts.faults[event.fault]++;
    if (event.fault != TILLSIM_LOST_CALL) tillsim_plan(till, &event);
    return event.number;
}

static bool is_too_fast(tillsim *till, int64_t now_ms) {
    uint32_t place = till->arrived % TILLSIM_RATE_CALLS;
    if (till->arrived >= TILLSIM_RATE_CALLS && now_ms - till->arrived_ms[place] < TILLSIM_RATE_MS) return true;
    till->arrived_ms[place] = now_ms;
    till->arrived++;
    return false;
}

static void arrive(tillsim *till, const tillsim_event *event) {
    tillsim_event back = {.kind = TILLSIM_ANSWERS_CALL};
    back.answer = (tillsim_answer){.call = event->number, .act = event->call.act, .result = TILLSIM_TOO_MANY};
    if (!is_too_fast(till, event->due_ms)) tillsim_serve(till, event, &back.answer);
    if (event->fault == TILLSIM_LOST_ANSWER) return;
    back.due_ms = event->due_ms + tillsim_between(till, WAY_LEAST_MS, WAY_MOST_MS);
    if (event->fault == TILLSIM_SLOW) back.due_ms += tillsim_between(till, SLOW_LEAST_MS, SLOW_MOST_MS);
    if (event->fault == TILLSIM_LATE_ANSWER) back.due_ms += tillsim_between(till, LATE_LEAST_MS, LATE_MOST_MS);
    tillsim_plan(till, &back);
    if (event->fault != TILLSIM_DOUBLED_ANSWER) return;
    back.due_ms += tillsim_between(till, AGAIN_LEAST_MS, AGAIN_MOST_MS);
    tillsim_plan(till, &back);
}

static bool take_due(tillsim *till, int64_t now_ms, tillsim_event *event) {
    uint32_t first = TILLSIM_WAITING;
    for (uint32_t index = 0; index < TILLSIM_WAITING && index < till->waiting_count; index++) {
        const tillsim_event *here = &till->waiting[index];
        if (here->due_ms > now_ms) continue;
        if (first == TILLSIM_WAITING || here->due_ms < till->waiting[first].due_ms ||
            (here->due_ms == till->waiting[first].due_ms && here->order < till->waiting[first].order)) {
            first = index;
        }
    }
    if (first == TILLSIM_WAITING) return false;
    *event = till->waiting[first];
    till->waiting_count--;
    till->waiting[first] = till->waiting[till->waiting_count];
    return true;
}

void tillsim_run(tillsim *till, int64_t now_ms) {
    tillsim_event event = {0};
    while (till->answer_count < TILLSIM_ANSWERS && take_due(till, now_ms, &event)) {
        if (event.kind == TILLSIM_ARRIVES) arrive(till, &event);
        if (event.kind == TILLSIM_PRINTS) tillsim_print(till, &event);
        if (event.kind != TILLSIM_ANSWERS_CALL) continue;
        till->answers[till->answer_count] = event.answer;
        till->answer_count++;
    }
}

bool tillsim_take(tillsim *till, int64_t now_ms, tillsim_answer *answer) {
    tillsim_run(till, now_ms);
    if (till->answer_count == 0) return false;
    *answer = till->answers[0];
    till->answer_count--;
    memmove(&till->answers[0], &till->answers[1], till->answer_count * sizeof till->answers[0]);
    return true;
}
