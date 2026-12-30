#ifndef SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_FUZZ_WORLD_H
#define SYSTEMS_VENUE_STAFF_ASSIGN_TESTS_ASSIGN_FUZZ_WORLD_H

#include "systems/venue/staff/assign/tests/assign_fuzz.h"

typedef struct fuzz_world {
    const shifts_roster *roster;
    shifts_event event;
    bool known;
    const shifts_entry *entry;
    shifts_shift shown[SHIFTS_PER_EVENT];
    size_t shown_count;
} fuzz_world;

typedef struct fuzz_put_input {
    const staff_put_shift *put;
    const uint8_t *tail;
    size_t tail_bytes;
    bool adding;
} fuzz_put_input;

__attribute__((warn_unused_result)) fuzz_world *fuzz_world_load(const shifts_roster *roster, const uint8_t event[STAFF_ID_BYTES]);
__attribute__((warn_unused_result)) const shifts_shift *fuzz_shown_at(const fuzz_world *held, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) const shifts_row *fuzz_row_at(const fuzz_world *held, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) uint8_t fuzz_room_reason(const fuzz_world *held);
__attribute__((warn_unused_result)) shifts_row fuzz_base_row(const fuzz_world *held, const shifts_shift *shift);
__attribute__((warn_unused_result)) uint8_t fuzz_fixed_reason(const fuzz_world *held, const staff_put_shift *put);
void fuzz_apply_fixed(shifts_row *row, const staff_put_shift *put);
__attribute__((warn_unused_result)) uint8_t fuzz_put_reason(const fuzz_world *held, const staff_put_shift *put, size_t tail_bytes, bool adding);
__attribute__((warn_unused_result)) unsigned fuzz_holders(const fuzz_world *held, uint32_t person, shifts_place place, uint8_t found[2]);
__attribute__((warn_unused_result)) bool fuzz_pay_fits(int32_t pay_cents);
__attribute__((warn_unused_result)) bool fuzz_row_fits(const shifts_row *row);
__attribute__((warn_unused_result)) bool fuzz_call_holds(const call_request *call);
__attribute__((warn_unused_result)) bool fuzz_text_valid(const uint8_t *bytes, size_t count);
void fuzz_note_model(const fuzz_world *held, const staff_put_shift *put, const uint8_t *text, fuzz_expect *expect);
__attribute__((warn_unused_result)) fuzz_expect fuzz_model_put(const shifts_roster *before, const fuzz_put_input *input);
__attribute__((warn_unused_result)) fuzz_expect fuzz_model_key(const shifts_roster *before, const staff_shift_key *key, bool removing);

#endif
