#ifndef SYSTEMS_DESK_GUEST_GUEST_GATE_GUEST_GATE_H
#define SYSTEMS_DESK_GUEST_GUEST_GATE_GUEST_GATE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/guest_launch/guest_launch.h"

enum {
    GUEST_GATE_ERR_LOCKED = 1,
    GUEST_GATE_ERR_CHORD = 2
};

enum {
    GUEST_NUMBER_NONE = 0,
    GUEST_NUMBER_BEGINNING = 1,
    GUEST_NUMBER_OPEN = 2,
    GUEST_NUMBER_CLOSING = 3,
    GUEST_NUMBER_ESCAPING = 4,
    GUEST_NUMBER_LEFT = 5
};

enum {
    GUEST_NUMBER_KEY_OTHER = 0,
    GUEST_NUMBER_KEY_BEGINS = 1,
    GUEST_NUMBER_KEY_CLOSES = 2,
    GUEST_NUMBER_KEY_ESCAPE = 3
};

typedef struct guest_gate_number {
    uint8_t phase;
    uint8_t stopped;
    uint8_t person;
    uint8_t unsure;
    uint8_t reserved[4];
} guest_gate_number;

typedef struct guest_gate_state {
    uint8_t locked;
    uint8_t held_mods;
    uint8_t alt_right;
    uint8_t enter_asked;
    uint8_t reserved[4];
} guest_gate_state;

_Static_assert(sizeof(guest_gate_state) == 8, "guest_gate_state is 8 bytes");

__attribute__((warn_unused_result)) uint32_t guest_gate_launch_arguments(const guest_launch_settings *settings, char *buffer,
                                    uint32_t buffer_bytes, uint32_t *arg_count);
__attribute__((warn_unused_result)) bool guest_gate_is_locked(const guest_gate_state *state);
__attribute__((warn_unused_result)) uint8_t guest_gate_held_mods(const guest_gate_state *state);
void guest_gate_number_pressed(guest_gate_number *number, uint8_t key_kind);
void guest_gate_number_done(guest_gate_number *number, uint8_t key_kind);
void guest_gate_number_refused(guest_gate_number *number, uint8_t key_kind);
void guest_gate_number_unknown(guest_gate_number *number);
__attribute__((warn_unused_result)) bool guest_gate_closing_escape_allowed(const guest_gate_number *number);
__attribute__((warn_unused_result)) bool guest_gate_number_half_typed(const guest_gate_number *number);
__attribute__((warn_unused_result)) uint16_t guest_gate_number_close_key(void);
__attribute__((warn_unused_result)) bool guest_gate_file_key_allowed(uint16_t key_code);

extern const ev_module guest_gate_module;

#endif
