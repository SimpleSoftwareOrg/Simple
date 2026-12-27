#ifndef LIB_MOD_LANDING_INTAKE_TESTS_INTAKE_KIT_H
#define LIB_MOD_LANDING_INTAKE_TESTS_INTAKE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/landing/intake/intake.h"
#include "lib/rt/evtest/evtest.h"

enum { INTAKE_KIT_READER = 901, INTAKE_KIT_OTHER_READER = 902, INTAKE_KIT_AUTHOR = 5000, INTAKE_KIT_OWNER = 4 };

typedef struct intake_kit_fit {
    uint64_t wanted;
    uint32_t change;
    uint32_t version;
    uint32_t on_landing;
    uint8_t result;
    uint8_t protected;
} intake_kit_fit;

bool intake_kit_open_empty(void);
void intake_kit_use(uint32_t project);
const intake_latest *intake_kit_latest(void);
bool intake_kit_open(void);
const intake_book *intake_kit_book(void);
evtest_rc intake_kit_fold(uint16_t bind, const void *payload, uint32_t bytes);
evtest_rc intake_kit_step(uint16_t bind, const void *payload, uint32_t bytes);
evtest_rc intake_kit_start(void);
evtest_rc intake_kit_tick(uint32_t seconds);
void intake_kit_clock_known(bool known);
bool intake_kit_quiet(void);
bool intake_kit_folds_again(void);
uint32_t intake_kit_count(uint16_t bind);
uint32_t intake_kit_records(void);
bool intake_kit_out(uint16_t bind, uint32_t which, void *event, uint32_t bytes);
ev_bytes intake_kit_tail(uint16_t bind, uint32_t which, uint32_t fixed);

void intake_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark);
landing_brought intake_kit_offer(uint32_t word, uint32_t mark);
landing_answered intake_kit_bring(const landing_brought *event);
landing_answered intake_kit_push(uint32_t word, uint32_t mark);
landing_answered intake_kit_push_as(uint32_t word, uint32_t mark, uint64_t run);
landing_agreed intake_kit_yes_of(uint32_t change, uint64_t run);
landing_answered intake_kit_agree(const landing_agreed *event);
landing_answered intake_kit_yes(uint32_t change);
landing_answered intake_kit_owner_yes(uint32_t change, uint32_t person);
landing_answered intake_kit_no(uint32_t change, uint8_t why);
landing_answered intake_kit_wish(uint32_t change, uint8_t what);
uint8_t intake_kit_left(uint32_t change, uint8_t costs);

intake_kit_fit intake_kit_trial(uint32_t change);
bool intake_kit_fitted(const intake_kit_fit *trial);
bool intake_kit_fits(uint32_t change);
bool intake_kit_seat(uint32_t word, uint32_t *change);
bool intake_kit_goes_back(uint32_t change, uint8_t why);
bool intake_kit_opens(const uint32_t *changes, uint8_t count);
bool intake_kit_said(uint8_t result, uint8_t refusal, uint32_t change);
bool intake_kit_lands(void);
bool intake_kit_moves(uint32_t landing);
bool intake_kit_moves_to(uint32_t landing, uint32_t mark);
bool intake_kit_door(uint8_t reason, uint8_t state);

#endif
