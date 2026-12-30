#ifndef LIB_MOD_LANDING_ORDER_TESTS_ORDER_KIT_H
#define LIB_MOD_LANDING_ORDER_TESTS_ORDER_KIT_H

#include "lib/sim/landline/landline_app.h"
#include "lib/rt/evtest/evtest.h"

enum { ORDER_KIT_ID_BYTES = 20, ORDER_KIT_LONG_S = 100000, ORDER_KIT_JOBS = 3 };

typedef struct order_kit_reply {
    uint32_t verdict;
    uint32_t red;
    uint32_t red_checks;
    uint32_t required;
    uint32_t covered;
    uint32_t stored;
    uint32_t level;
    const char *not_covered;
    const char *lists;
    uint8_t what;
    bool another_key;
    bool another_answer;
    bool lost;
    bool cut;
    bool without_checks;
    bool idle_check;
    bool fewer_checks;
    bool trial_check;
    bool red_on_trial;
    bool with_log;
} order_kit_reply;

typedef struct order_kit_settings {
    hands_projects homes;
    order_projects projects;
} order_kit_settings;

__attribute__((warn_unused_result)) order_kit_settings *order_kit_fill(void);
__attribute__((warn_unused_result)) const order_kit_settings *order_kit_set(void);
__attribute__((warn_unused_result)) const order_project *order_kit_project(uint32_t project);
__attribute__((warn_unused_result)) const hands_project *order_kit_home(uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_open_filled(void);
__attribute__((warn_unused_result)) bool order_kit_open(void);
__attribute__((warn_unused_result)) evtest_rc order_kit_step(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool order_kit_tick(uint32_t seconds);
__attribute__((warn_unused_result)) bool order_kit_start(uint64_t starts);
__attribute__((warn_unused_result)) bool order_kit_start_filled(uint64_t starts);
void order_kit_clock(int32_t seconds);
void order_kit_clock_known(bool known);
__attribute__((warn_unused_result)) bool order_kit_folds_again(void);
__attribute__((warn_unused_result)) uint64_t order_kit_seq(void);
__attribute__((warn_unused_result)) uint32_t order_kit_count(uint16_t kind);
__attribute__((warn_unused_result)) bool order_kit_out(uint16_t kind, uint32_t which, void *event, uint32_t bytes);
__attribute__((warn_unused_result)) ev_bytes order_kit_tail(uint16_t kind, uint32_t which, uint32_t fixed);

__attribute__((warn_unused_result)) const unsigned char *order_kit_blob(void *context, const unsigned char *hash, uint32_t *bytes);
__attribute__((warn_unused_result)) const order_book *order_kit_book(void);
__attribute__((warn_unused_result)) const intake_book *order_kit_intake(void);
__attribute__((warn_unused_result)) const order_line *order_kit_line(uint32_t project);
void order_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark);

__attribute__((warn_unused_result)) bool order_kit_latest(uint32_t project, uint32_t landing, uint32_t mark);
__attribute__((warn_unused_result)) landing_moved_outside order_kit_opened_place(uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_seen_outside(const landing_moved_outside *event);
__attribute__((warn_unused_result)) bool order_kit_offer(uint32_t change, uint32_t version, uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_fits(uint32_t change, uint8_t guard);
__attribute__((warn_unused_result)) bool order_kit_tried(uint32_t change, uint8_t result);
__attribute__((warn_unused_result)) bool order_kit_yes(uint32_t change, uint32_t reader);
__attribute__((warn_unused_result)) bool order_kit_joins(uint32_t change, uint32_t seat, uint8_t class);
__attribute__((warn_unused_result)) bool order_kit_holds(uint32_t change, uint8_t why);
__attribute__((warn_unused_result)) bool order_kit_leaves(uint32_t change);
__attribute__((warn_unused_result)) bool order_kit_ready(uint32_t change, uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_wish(uint8_t what, uint8_t reason);

__attribute__((warn_unused_result)) bool order_kit_answers(uint32_t project, const order_kit_reply *says);
__attribute__((warn_unused_result)) bool order_kit_lists(uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_green(uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_commits(uint32_t project, uint8_t result);
__attribute__((warn_unused_result)) bool order_kit_stores_move(uint32_t project);
__attribute__((warn_unused_result)) bool order_kit_says_moved(uint32_t project, uint8_t result);
__attribute__((warn_unused_result)) landing_said order_kit_word(uint32_t project, uint8_t result);
__attribute__((warn_unused_result)) bool order_kit_says(const landing_said *event);
__attribute__((warn_unused_result)) bool order_kit_until(uint32_t project, order_stage stage);
__attribute__((warn_unused_result)) bool order_kit_begins(uint32_t change);
__attribute__((warn_unused_result)) bool order_kit_stands_at(uint32_t change, order_stage stage);
__attribute__((warn_unused_result)) const landing_told *order_kit_last_told(void);
__attribute__((warn_unused_result)) const landing_left *order_kit_last_left(void);

#endif
