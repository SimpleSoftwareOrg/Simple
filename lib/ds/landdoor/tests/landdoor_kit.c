#include "lib/ds/landdoor/tests/landdoor_kit.h"

#include <stdbool.h>
#include <string.h>

static landdoor_rc tell(landdoor *door, landdoor_kind kind, landdoor_reason reason, uint32_t time_s) {
    return landdoor_apply(door, &(landdoor_fact){.kind = kind, .reason = reason, .time_s = time_s});
}

bool landdoor_kit_open(landdoor *door) {
    memset(door, 0, sizeof *door);
    return landdoor_kit_start(door, LANDDOOR_KIT_START) == LANDDOOR_APPLIED &&
           landdoor_kit_gone(door, LANDDOOR_OTHER_WRITER) == LANDDOOR_APPLIED &&
           landdoor_kit_gone(door, LANDDOOR_ONE_COPY) == LANDDOOR_APPLIED;
}

landdoor_rc landdoor_kit_start(landdoor *door, uint32_t time_s) {
    return tell(door, LANDDOOR_STARTED, LANDDOOR_NO_REASON, time_s);
}

landdoor_rc landdoor_kit_begin(landdoor *door, landdoor_reason reason, uint32_t time_s) {
    return tell(door, LANDDOOR_BEGAN, reason, time_s);
}

landdoor_rc landdoor_kit_gone(landdoor *door, landdoor_reason reason) {
    return tell(door, LANDDOOR_GONE, reason, LANDDOOR_KIT_START);
}

landdoor_rc landdoor_kit_person(landdoor *door, landdoor_reason reason) {
    return tell(door, LANDDOOR_PERSON_OPENED, reason, LANDDOOR_KIT_START);
}

static landdoor_fact about(landdoor_kind kind, uint32_t number) {
    landdoor_fact fact = {.kind = kind, .reason = LANDDOOR_ANSWER_WITHDRAWN};
    memcpy(&fact.question[LANDDOOR_QUESTION_BYTES - sizeof number], &number, sizeof number);
    return fact;
}

landdoor_rc landdoor_kit_withdraw(landdoor *door, uint32_t number, uint32_t time_s) {
    landdoor_fact fact = about(LANDDOOR_BEGAN, number);
    fact.time_s = time_s;
    return landdoor_apply(door, &fact);
}

landdoor_rc landdoor_kit_rebuilt(landdoor *door, uint32_t number, bool fresh, bool green) {
    landdoor_fact fact = about(LANDDOOR_GONE, number);
    fact.fresh = fresh;
    fact.green = green;
    return landdoor_apply(door, &fact);
}

landdoor_way landdoor_kit_way(const landdoor *door) {
    landdoor_view view;
    landdoor_look(door, &view);
    return view.way;
}

landdoor_held landdoor_kit_held(const landdoor *door, landdoor_reason reason) {
    landdoor_view view;
    landdoor_look(door, &view);
    for (uint32_t index = 0; index < view.count; index++) {
        if (view.held[index].reason == reason) return view.held[index];
    }
    return (landdoor_held){.reason = LANDDOOR_NO_REASON};
}
