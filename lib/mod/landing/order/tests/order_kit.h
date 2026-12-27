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

order_kit_settings *order_kit_fill(void);
const order_kit_settings *order_kit_set(void);
const order_project *order_kit_project(uint32_t project);
const hands_project *order_kit_home(uint32_t project);
bool order_kit_open_filled(void);
bool order_kit_open(void);
evtest_rc order_kit_step(uint16_t kind, const void *payload, uint32_t bytes);
bool order_kit_tick(uint32_t seconds);
bool order_kit_start(uint64_t starts);
void order_kit_clock(int32_t seconds);
void order_kit_clock_known(bool known);
bool order_kit_folds_again(void);
uint64_t order_kit_seq(void);
uint32_t order_kit_count(uint16_t kind);
bool order_kit_out(uint16_t kind, uint32_t which, void *event, uint32_t bytes);
ev_bytes order_kit_tail(uint16_t kind, uint32_t which, uint32_t fixed);

const unsigned char *order_kit_blob(void *context, const unsigned char *hash, uint32_t *bytes);
const order_book *order_kit_book(void);
const intake_book *order_kit_intake(void);
const order_line *order_kit_line(uint32_t project);
void order_kit_id(uint8_t place[LANDING_DIGEST_BYTES], uint32_t mark);

bool order_kit_latest(uint32_t project, uint32_t landing, uint32_t mark);
landing_moved_outside order_kit_opened_place(uint32_t project);
bool order_kit_seen_outside(const landing_moved_outside *event);
bool order_kit_offer(uint32_t change, uint32_t version, uint32_t project);
bool order_kit_fits(uint32_t change, uint8_t guard);
bool order_kit_tried(uint32_t change, uint8_t result);
bool order_kit_yes(uint32_t change, uint32_t reader);
bool order_kit_joins(uint32_t change, uint32_t seat, uint8_t class);
bool order_kit_holds(uint32_t change, uint8_t why);
bool order_kit_leaves(uint32_t change);
bool order_kit_ready(uint32_t change, uint32_t project);
bool order_kit_wish(uint8_t what, uint8_t reason);

bool order_kit_answers(uint32_t project, const order_kit_reply *says);
bool order_kit_lists(uint32_t project);
bool order_kit_green(uint32_t project);
bool order_kit_commits(uint32_t project, uint8_t result);
bool order_kit_stores_move(uint32_t project);
bool order_kit_says_moved(uint32_t project, uint8_t result);
landing_said order_kit_word(uint32_t project, uint8_t result);
bool order_kit_says(const landing_said *event);
bool order_kit_until(uint32_t project, order_stage stage);
bool order_kit_begins(uint32_t change);
bool order_kit_stands_at(uint32_t change, order_stage stage);
const landing_told *order_kit_last_told(void);
const landing_left *order_kit_last_left(void);

#endif
