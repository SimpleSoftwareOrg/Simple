#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_night/src/costs_night_part.h"

static costs_night_loose *loose_at(costs_night *out, uint8_t position) {
    for (uint32_t index = 0; index < out->n_loose; index++)
        if (out->loose[index].position == position) return &out->loose[index];
    if (out->n_loose >= COSTS_NIGHT_LOOSE_CAP) return NULL;
    out->loose[out->n_loose].position = position;
    return &out->loose[out->n_loose++];
}

static bool stood_before(const costs_night_scratch *scratch, uint32_t upto) {
    const costs_shift *shift = &scratch->shifts[upto];
    for (uint32_t index = 0; index < upto; index++)
        if (scratch->shifts[index].position == shift->position && scratch->shifts[index].person == shift->person) return true;
    return false;
}

void costs_night_take_loose(const costs_night_input *input, const costs_night_scratch *scratch, costs_night *out) {
    for (uint32_t index = 0; index < scratch->n_live_shifts; index++) {
        const costs_shift *shift = &scratch->shifts[index];
        costs_night_loose *loose;
        if (costs_person_salaried(input->book, shift->person, input->day)) continue;
        if (costs_position_owner(input->book, shift->position, input->day) != 0) continue;
        loose = loose_at(out, shift->position);
        if (loose == NULL) {
            out->reasons |= COSTS_NIGHT_LEFT_LIMIT;
            continue;
        }
        if (!stood_before(scratch, index)) loose->persons++;
        if (shift->has_pay) loose->pay_cents += shift->pay_cents;
        else loose->unpaid = true;
    }
}
