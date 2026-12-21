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

typedef struct guest_gate_state {
    uint8_t locked;
    uint8_t held_mods;
    uint8_t reserved[6];
} guest_gate_state;

_Static_assert(sizeof(guest_gate_state) == 8, "guest_gate_state is 8 bytes");

uint32_t guest_gate_launch_arguments(const guest_launch_settings *settings, char *buffer,
                                    uint32_t buffer_bytes, uint32_t *arg_count);
bool guest_gate_is_locked(const guest_gate_state *state);
uint8_t guest_gate_held_mods(const guest_gate_state *state);

extern const ev_module guest_gate_module;

#endif
