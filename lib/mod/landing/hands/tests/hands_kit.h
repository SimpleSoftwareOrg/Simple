#ifndef LIB_MOD_LANDING_HANDS_TESTS_HANDS_KIT_H
#define LIB_MOD_LANDING_HANDS_TESTS_HANDS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/landing/hands/hands.h"
#include "lib/rt/evtest/evtest.h"

enum { HANDS_KIT_READER = 901, HANDS_KIT_OWNER = 4, HANDS_KIT_SETTLED = 812, HANDS_KIT_ID_BYTES = 20, HANDS_KIT_BLOB_ROOM = 300000 };

typedef struct hands_kit_yes_row {
    uint32_t change;
    uint64_t run;
    uint32_t person;
    uint8_t kind;
    uint8_t result;
    uint8_t class;
} hands_kit_yes_row;

typedef struct hands_kit_wish {
    uint32_t first;
    uint8_t count;
    uint8_t what;
    uint8_t id_bytes;
} hands_kit_wish;

typedef struct hands_kit_open_row {
    uint32_t first;
    uint32_t build;
    uint32_t project;
    uint8_t count;
    uint8_t another_commit;
    uint8_t another_question;
    uint8_t good;
    uint8_t from_nothing;
    uint8_t id_bytes;
    uint32_t takes_back;
} hands_kit_open_row;

enum { HANDS_KIT_LONG_S = 1200 };

typedef struct hands_kit_end {
    int32_t code;
    uint32_t chunks;
    uint8_t term;
    uint8_t cut;
} hands_kit_end;

__attribute__((warn_unused_result)) bool hands_kit_open(void);
__attribute__((warn_unused_result)) const hands_book *hands_kit_book(void);
__attribute__((warn_unused_result)) const hands_order *hands_kit_order(uint64_t order);
__attribute__((warn_unused_result)) evtest_rc hands_kit_step(uint16_t bind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool hands_kit_start(uint64_t starts);
__attribute__((warn_unused_result)) bool hands_kit_start_without(uint64_t starts, uint32_t project);
__attribute__((warn_unused_result)) bool hands_kit_tick(uint32_t seconds);
void hands_kit_clock(int32_t seconds);
void hands_kit_clock_known(bool known);
__attribute__((warn_unused_result)) bool hands_kit_folds_again(void);
__attribute__((warn_unused_result)) uint64_t hands_kit_seq(void);
__attribute__((warn_unused_result)) uint32_t hands_kit_count(uint16_t bind);
__attribute__((warn_unused_result)) bool hands_kit_out(uint16_t bind, uint32_t which, void *event, uint32_t bytes);
__attribute__((warn_unused_result)) ev_bytes hands_kit_tail(uint16_t bind, uint32_t which, uint32_t fixed);

void hands_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark);
void hands_kit_hex(char name[HANDS_NAME_BYTES], const uint8_t *bytes, uint32_t count);
__attribute__((warn_unused_result)) bool hands_kit_offer(uint32_t change, uint32_t project);
__attribute__((warn_unused_result)) bool hands_kit_offer_of(uint32_t change, uint32_t version, uint32_t project);
__attribute__((warn_unused_result)) bool hands_kit_yes(const hands_kit_yes_row *yes);
__attribute__((warn_unused_result)) bool hands_kit_ask(uint32_t project, uint32_t build);
__attribute__((warn_unused_result)) bool hands_kit_ask_fresh(uint32_t project, uint32_t build);
__attribute__((warn_unused_result)) bool hands_kit_ask_check(uint32_t project, uint32_t build);
__attribute__((warn_unused_result)) bool hands_kit_ask_list(uint32_t project, uint32_t build);
__attribute__((warn_unused_result)) bool hands_kit_ask_another_key(uint32_t project, uint32_t build);
__attribute__((warn_unused_result)) uint64_t hands_kit_want(const hands_kit_wish *wish);
__attribute__((warn_unused_result)) uint64_t hands_kit_opens(const hands_kit_open_row *open);
void hands_kit_keep_answer(void);
__attribute__((warn_unused_result)) core_str_t hands_kit_answer(void);
__attribute__((warn_unused_result)) core_str_t hands_kit_text(void);
__attribute__((warn_unused_result)) bool hands_kit_store(uint64_t order, uint8_t outcome);
__attribute__((warn_unused_result)) bool hands_kit_ready_to_move(void);
__attribute__((warn_unused_result)) uint64_t hands_kit_two_open(void);
__attribute__((warn_unused_result)) bool hands_kit_fit_runs(uint32_t change, uint64_t *order);
__attribute__((warn_unused_result)) bool hands_kit_move_runs(uint64_t *order);

void hands_kit_keep(const uint8_t hash[LANDING_DIGEST_BYTES], core_str_t text);
__attribute__((warn_unused_result)) bool hands_kit_prints(uint64_t order, core_str_t text);
__attribute__((warn_unused_result)) bool hands_kit_prints_as(uint64_t order, core_str_t text, uint32_t length);
__attribute__((warn_unused_result)) bool hands_kit_ends(uint64_t order, const hands_kit_end *end);
__attribute__((warn_unused_result)) bool hands_kit_answers(uint64_t order, core_str_t text);
__attribute__((warn_unused_result)) core_str_t hands_kit_fitted(uint64_t order, landorder_fitted *said);
__attribute__((warn_unused_result)) core_str_t hands_kit_moved(uint64_t order, landorder_moved *said);
__attribute__((warn_unused_result)) core_str_t hands_kit_fits(uint64_t order);
__attribute__((warn_unused_result)) core_str_t hands_kit_lands(uint64_t order);

#endif
