#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/landing/intake/tests/intake_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 64, CHANGES = 6, WORDS = 4 };

static uint32_t change_of(uint8_t code) {
    return 1u + code % CHANGES;
}

static void op_push(const uint8_t *code) {
    (void)intake_kit_push(1u + code[1] % WORDS, code[2]);
}

static bool brought_it(const landing_agreed *event, const intake_offer *offer) {
    bool same = offer->change == event->change || memcmp(offer->commit, event->commit, sizeof event->commit) == 0;
    return offer->change != 0 && offer->author.run.seq == event->run.seq && same;
}

static bool is_by_an_author(const landing_agreed *event) {
    const intake_book *book = intake_kit_book();
    bool found = false;
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) found = found || brought_it(event, &book->changes[index].offer);
    for (uint32_t index = 0; index < INTAKE_PAST; index++) found = found || brought_it(event, &book->past[index].offer);
    return found;
}

static void op_yes(const uint8_t *code) {
    landing_agreed event = intake_kit_yes_of(change_of(code[1]), INTAKE_KIT_READER + code[2] % 3u);
    if (code[3] % 8u == 0) event.version = 1;
    if (code[3] % 8u == 1) event.commit[0] ^= 1;
    if (code[3] % 8u == 2) event.run.seq = INTAKE_KIT_AUTHOR + 1u + code[2] % WORDS;
    bool author = is_by_an_author(&event);
    if (intake_kit_agree(&event).result == LANDING_RESULT_TAKEN && author) abort();
}

static void op_owner(const uint8_t *code) {
    (void)intake_kit_owner_yes(change_of(code[1]), INTAKE_KIT_OWNER);
}

static void op_no(const uint8_t *code) {
    (void)intake_kit_no(change_of(code[1]), 1u + code[2] % 3u);
}

static void op_stop(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    const intake_change *row = intake_find(intake_kit_book(), change);
    if (row == NULL) return;
    uint32_t readers = row->yes.reader_count;
    (void)intake_kit_wish(change, code[2] % 2u == 0 ? LANDING_WISH_STOP : LANDING_WISH_OPEN);
    landing_answered answer = {.about = intake_kit_book()->heard.seq, .change = change, .version = row->offer.version,
                               .result = LANDING_RESULT_TAKEN};
    if (intake_kit_step(INTAKE_BIND_ANSWERED, &answer, sizeof answer) != EVTEST_OK || row->yes.reader_count != readers) abort();
}

static void op_out(const uint8_t *code) {
    (void)intake_kit_wish(change_of(code[1]), LANDING_WISH_OUT);
}

static void op_fitted(const uint8_t *code) {
    static const uint8_t results[] = {LANDING_FITTED_FITS, LANDING_FITTED_FITS, LANDING_FITTED_FITS, LANDING_FITTED_NOT_LATEST,
                                      LANDING_FITTED_MAKE_AGAIN, LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_NOT_HERE,
                                      LANDING_FITTED_NOT_KNOWN, LANDING_FITTED_LATEST_NOT_HERE};
    intake_kit_fit trial = intake_kit_trial(change_of(code[1]));
    if (trial.on_landing == 0) return;
    trial.result = results[code[2] % sizeof results];
    trial.protected = code[3] % 16u > 4 ? LANDING_GUARD_NOBODY : code[3] % 16u;
    if (!intake_kit_fitted(&trial)) abort();
}

static void op_left(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    const intake_change *row = intake_find(intake_kit_book(), change);
    if (row == NULL || row->offer.project != intake_kit_latest()->project || intake_kit_latest()->open != 0) return;
    if (!intake_kit_goes_back(change, code[2] % 2u == 0 ? LANDING_LEFT_RED : LANDING_LEFT_SLOW)) abort();
}

static void op_opens(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    const intake_change *row = intake_find(intake_kit_book(), change);
    if (row == NULL || !intake_may_land(intake_kit_book(), change)) return;
    if (row->offer.project == intake_kit_latest()->project && !intake_kit_opens(&change, 1)) abort();
}

static void op_said(const uint8_t *code) {
    if (intake_kit_latest()->open == 0) return;
    if (code[1] % 2u == 0 && !intake_kit_lands()) abort();
    if (code[1] % 2u != 0 && !intake_kit_said(3u + code[2] % 6u, code[2] % 6u == 0 ? 1u + code[3] % 14u : 0, change_of(code[1]))) abort();
}

static void op_moves(const uint8_t *code) {
    if (!intake_kit_moves(intake_kit_latest()->landing + code[1] % 4u)) abort();
}

static void op_time(const uint8_t *code) {
    evtest_rc code_of_step = code[1] % 8u == 0 ? intake_kit_start() : intake_kit_tick(1u + code[2]);
    if (code_of_step != EVTEST_OK) abort();
}

typedef void (*fuzz_op)(const uint8_t *code);

static const fuzz_op ops[] = {op_push, op_push, op_yes, op_yes, op_owner, op_no, op_out, op_fitted, op_fitted, op_fitted,
                              op_opens, op_opens, op_said, op_said, op_moves, op_time, op_left, op_stop};

static void check_places(void) {
    const intake_book *book = intake_kit_book();
    for (uint32_t index = 0; index < INTAKE_CHANGES; index++) {
        const intake_change *row = &book->changes[index];
        if (row->seat != 0 && row->held_why == LANDING_HELD_NO_ANSWER) abort();
        if (row->seat == 0) continue;
        if (row->yes.reader_count == 0 || row->seat > book->newest_seat || row->offer.change == 0) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t steps = 0;
    if (!intake_kit_open()) abort();
    for (size_t offset = 0; offset + OP_BYTES <= size && steps < OPS_MOST; offset += OP_BYTES) {
        intake_kit_use(1u + data[offset] / 16u % 2u);
        ops[data[offset] % (sizeof ops / sizeof ops[0])](data + offset);
        check_places();
        steps++;
    }
    if (!intake_kit_folds_again()) abort();
    return 0;
}
