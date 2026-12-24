#include <stddef.h>

#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/shared/key_plan/key_plan.h"

void guest_gate_number_pressed(guest_gate_number *number, uint8_t key_kind) {
    if (number == NULL) return;
    if (key_kind == GUEST_NUMBER_KEY_BEGINS) *number = (guest_gate_number){.phase = GUEST_NUMBER_BEGINNING};
    if (key_kind == GUEST_NUMBER_KEY_CLOSES && number->phase == GUEST_NUMBER_OPEN) number->phase = GUEST_NUMBER_CLOSING;
    if (key_kind == GUEST_NUMBER_KEY_ESCAPE && number->phase == GUEST_NUMBER_OPEN) number->phase = GUEST_NUMBER_ESCAPING;
}

void guest_gate_number_done(guest_gate_number *number, uint8_t key_kind) {
    if (number == NULL) return;
    if (key_kind == GUEST_NUMBER_KEY_BEGINS && number->phase == GUEST_NUMBER_BEGINNING) number->phase = GUEST_NUMBER_OPEN;
    bool closed = key_kind == GUEST_NUMBER_KEY_CLOSES && number->phase == GUEST_NUMBER_CLOSING;
    bool escaped = key_kind == GUEST_NUMBER_KEY_ESCAPE && number->phase == GUEST_NUMBER_ESCAPING;
    if (closed || escaped) *number = (guest_gate_number){.phase = GUEST_NUMBER_NONE};
}

void guest_gate_number_refused(guest_gate_number *number, uint8_t key_kind) {
    if (number == NULL) return;
    if (key_kind == GUEST_NUMBER_KEY_BEGINS && number->phase == GUEST_NUMBER_BEGINNING) number->phase = GUEST_NUMBER_NONE;
    if (key_kind == GUEST_NUMBER_KEY_CLOSES && number->phase == GUEST_NUMBER_CLOSING) number->phase = GUEST_NUMBER_OPEN;
    if (key_kind == GUEST_NUMBER_KEY_ESCAPE && number->phase == GUEST_NUMBER_ESCAPING) number->phase = GUEST_NUMBER_LEFT;
}

void guest_gate_number_unknown(guest_gate_number *number) {
    if (number == NULL) return;
    number->unsure = 1u;
    number->stopped = 1u;
    if (number->phase == GUEST_NUMBER_ESCAPING) number->phase = GUEST_NUMBER_LEFT;
}

bool guest_gate_closing_escape_allowed(const guest_gate_number *number) {
    if (number == NULL || number->phase != GUEST_NUMBER_OPEN) return false;
    return number->stopped != 0u && number->person == 0u && number->unsure == 0u;
}

bool guest_gate_number_half_typed(const guest_gate_number *number) {
    if (number == NULL || number->phase == GUEST_NUMBER_NONE || number->stopped == 0u) return false;
    return number->phase != GUEST_NUMBER_ESCAPING && !guest_gate_closing_escape_allowed(number);
}

bool guest_gate_file_key_allowed(uint16_t key_code) {
    bool writes = key_code >= GUEST_KEY_A && key_code <= GUEST_KEY_SPACE;
    return writes || key_code == GUEST_KEY_SHIFT || key_code == GUEST_KEY_ALT_RIGHT;
}

uint16_t guest_gate_number_close_key(void) {
    return KEY_PLAN_NUMBER_CLOSE_KEY;
}
