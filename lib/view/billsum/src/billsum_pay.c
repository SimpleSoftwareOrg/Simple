#include <stdbool.h>
#include <stddef.h>

#include "lib/view/billsum/billsum.h"

enum { NOTE_KINDS = 6, LARGEST_NOTE_CENTS = 20000, WHOLE_PERCENT = 100 };
enum { LARGEST_DUE_CENTS = BILLSUM_TURNOVER_CENTS + BILLSUM_TIP_CENTS, LARGEST_GIVEN_CENTS = LARGEST_DUE_CENTS + LARGEST_NOTE_CENTS };

static const int64_t note_cents[NOTE_KINDS] = {500, 1000, 2000, 5000, 10000, LARGEST_NOTE_CENTS};

static bool rates_rise(const uint8_t rates[BILLSUM_TIP_RATES]) {
    uint32_t before = 0;
    for (uint32_t index = 0; index < BILLSUM_TIP_RATES; index++) {
        if (rates[index] <= before || rates[index] > BILLSUM_RATE_PERCENT) return false;
        before = rates[index];
    }
    return true;
}

static int64_t rounded_tip(int64_t turnover_cents, uint8_t rate) {
    int64_t step = (int64_t)BILLSUM_TIP_STEP_CENTS * WHOLE_PERCENT;
    return (turnover_cents * rate + step / 2) / step * BILLSUM_TIP_STEP_CENTS;
}

billsum_answer billsum_suggest_tips(int64_t turnover_cents, const uint8_t rates[BILLSUM_TIP_RATES], billsum_tips *tips) {
    int64_t least = BILLSUM_TIP_STEP_CENTS;
    if (turnover_cents <= 0 || turnover_cents > BILLSUM_TURNOVER_CENTS) return BILLSUM_BAD_AMOUNT;
    if (!rates_rise(rates)) return BILLSUM_BAD_RATES;
    *tips = (billsum_tips){0};
    for (uint32_t index = 0; index < BILLSUM_TIP_RATES; index++) {
        int64_t cents = rounded_tip(turnover_cents, rates[index]);
        if (cents < least) cents = least;
        if (cents > BILLSUM_TIP_CENTS) break;
        tips->cents[index] = cents;
        tips->count++;
        least = cents + BILLSUM_TIP_STEP_CENTS;
    }
    return BILLSUM_FINE;
}

billsum_answer billsum_change(int64_t due_cents, int64_t given_cents, int64_t *change_cents) {
    if (due_cents <= 0 || due_cents > LARGEST_DUE_CENTS || given_cents > LARGEST_GIVEN_CENTS) return BILLSUM_BAD_AMOUNT;
    if (given_cents < due_cents) return BILLSUM_TOO_LITTLE_GIVEN;
    *change_cents = given_cents - due_cents;
    return BILLSUM_FINE;
}

billsum_notes billsum_notes_above(int64_t due_cents) {
    billsum_notes notes = {0};
    if (due_cents <= 0) return notes;
    for (uint32_t index = 0; index < NOTE_KINDS && notes.count < BILLSUM_NOTES; index++) {
        if (note_cents[index] <= due_cents) continue;
        notes.cents[notes.count] = note_cents[index];
        notes.count++;
    }
    return notes;
}

billsum_answer billsum_share(int64_t total_cents, uint32_t parts, uint32_t part, int64_t *cents) {
    if (parts == 0 || parts > BILLSUM_PARTS || part >= parts) return BILLSUM_BAD_PARTS;
    if (total_cents <= 0 || total_cents > LARGEST_DUE_CENTS) return BILLSUM_BAD_AMOUNT;
    if (total_cents < (int64_t)parts) return BILLSUM_ROUNDED_AWAY;
    *cents = total_cents / parts + ((int64_t)part < total_cents % parts ? 1 : 0);
    return BILLSUM_FINE;
}
