#include "lib/mod/resilience/catalog/resilience_checks.h"

bool resilience_restart_asked_sound(const resilience_restart_asked *asked) {
    return asked->boot != 0;
}

bool resilience_machine_busy_sound(const resilience_machine_busy *busy) {
    return busy->boot != 0;
}

bool resilience_hold_restart_sound(const resilience_hold_restart *hold) {
    return hold->boot != 0;
}

bool resilience_empty_machine_sound(const resilience_empty_machine *empty) {
    if (empty->boot == 0) return false;
    if (empty->sign == RESILIENCE_BEGINS) return empty->why == RESILIENCE_EMPTY_BEGINS || empty->why > RESILIENCE_EMPTY_GIVEN_UP;
    return empty->sign != RESILIENCE_ENDS || empty->why != RESILIENCE_EMPTY_BEGINS;
}

bool resilience_restart_now_sound(const resilience_restart_now *now) {
    return now->boot != 0;
}

bool resilience_restart_done_sound(const resilience_restart_done *done) {
    return done->boot_before != 0 && done->boot_after != 0 && done->boot_before != done->boot_after;
}

bool resilience_hand_over_sound(const resilience_hand_over *hand) {
    return hand->from != hand->into && (hand->why == RESILIENCE_HAND_TO_EMPTY) == (hand->asked != 0);
}
