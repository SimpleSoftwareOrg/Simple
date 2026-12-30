#ifndef LIB_MOD_EXPLORE_EXPLOREBOOK_TESTS_EXPLOREBOOK_KIT_H
#define LIB_MOD_EXPLORE_EXPLOREBOOK_TESTS_EXPLOREBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/explore/explorebook/explorebook.h"
#include "lib/rt/evtest/evtest.h"

enum {
    EXPLOREBOOK_TEST_BASE = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS,
    EXPLOREBOOK_TEST_AREA_BYTES = 1048576,
    EXPLOREBOOK_TEST_JOURNAL_BYTES = 1048576,
    EXPLOREBOOK_TEST_STEP_BYTES = 65536,
    EXPLOREBOOK_TEST_BUF_BYTES = 8192,
    EXPLOREBOOK_TEST_HIST_BYTES = 262144,
    EXPLOREBOOK_TEST_HIST_MAX = 512,
    EXPLOREBOOK_TEST_DAY_S = 86400
};

typedef struct explorebook_test_hist_rec {
    ev_head head;
    uint32_t offset;
    uint32_t slot;
} explorebook_test_hist_rec;

typedef struct explorebook_test_run {
    evtest_kit kit;
    ev_instance instance;
    ev_subsystem subsystem;
    ev_bind binds[EXPLOREBOOK_BIND_COUNT];
    evtest_need_config need;
    explorebook_state state;
    explorebook_state initial;
    explorebook_scratch scratch;
    unsigned char area[EXPLOREBOOK_TEST_AREA_BYTES];
    unsigned char journal[EXPLOREBOOK_TEST_JOURNAL_BYTES];
    unsigned char buf[EXPLOREBOOK_TEST_BUF_BYTES];
    unsigned char hist[EXPLOREBOOK_TEST_HIST_BYTES];
    explorebook_test_hist_rec hist_recs[EXPLOREBOOK_TEST_HIST_MAX];
    uint32_t slot_totals[EXPLOREBOOK_BIND_COUNT];
    uint32_t hist_used;
    uint32_t hist_count;
    int64_t now_s;
    uint32_t last_outputs;
} explorebook_test_run;

typedef struct explorebook_test_raw_args {
    const void *payload;
    uint32_t len;
    int64_t sec;
    uint16_t slot;
} explorebook_test_raw_args;

typedef struct explorebook_test_switch_args {
    uint64_t answer_to;
    uint32_t target;
    uint32_t person;
    uint8_t is_on;
    uint8_t caller;
} explorebook_test_switch_args;

typedef struct explorebook_test_limit_args {
    uint64_t answer_to;
    uint32_t limit;
    uint32_t person;
    uint8_t caller;
} explorebook_test_limit_args;

typedef struct explorebook_test_target_args {
    uint64_t version;
    uint64_t good_version;
    uint64_t app_first;
    uint64_t screens_first;
    uint32_t target;
    uint32_t project;
    uint8_t rank;
    uint8_t kind;
    uint8_t is_on;
    uint8_t live;
    const char *name;
} explorebook_test_target_args;

typedef struct explorebook_test_judged_args {
    uint64_t version;
    uint32_t target;
    const explore_judged_row *rows;
    uint16_t count;
} explorebook_test_judged_args;

typedef struct explorebook_test_found_args {
    uint64_t version;
    uint64_t cause;
    uint64_t rule_part;
    uint32_t target;
    uint32_t steps;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t way;
    const char *rule_text;
} explorebook_test_found_args;

typedef struct explorebook_test_again_args {
    uint64_t version;
    uint64_t cause;
    uint32_t target;
    uint32_t times;
} explorebook_test_again_args;

typedef struct explorebook_test_checked_args {
    uint64_t find;
    uint64_t cause;
    uint32_t steps;
    uint8_t runs;
    uint8_t came_back;
    uint8_t end;
    uint8_t finished;
    uint8_t digest_mark;
    uint32_t list_bytes;
} explorebook_test_checked_args;

typedef struct explorebook_test_closed_args {
    uint64_t case_number;
    uint64_t version;
    uint64_t cause;
    uint64_t app_first;
    uint64_t screens_first;
    uint64_t good_version;
    uint64_t said;
    uint32_t target;
    uint32_t project;
    uint32_t person;
    uint8_t how;
    uint8_t quiet;
} explorebook_test_closed_args;

typedef struct explorebook_test_named_args {
    uint64_t version;
    uint64_t rule_part;
    uint32_t target;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t ended;
    const char *rule_text;
    const char *sentence;
} explorebook_test_named_args;

typedef struct explorebook_test_said_args {
    uint64_t rule_part;
    uint64_t case_number;
    uint64_t answer_to;
    uint32_t target;
    uint32_t person;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t say;
    uint8_t caller;
    uint8_t with_reason;
} explorebook_test_said_args;

typedef struct explorebook_test_simple_case_args {
    uint64_t version;
    uint64_t cause;
    uint64_t rule_part;
    uint32_t target;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t runs;
    uint8_t came_back;
} explorebook_test_simple_case_args;

typedef struct explorebook_test_found_event {
    ev_head head;
    const unsigned char *payload;
    uint32_t occurrence;
    uint16_t slot;
} explorebook_test_found_event;

typedef struct explorebook_test_opened_out {
    ev_head head;
    explore_case_opened opened;
    unsigned char tail[EXPLORE_NAME_MOST + EXPLORE_RULE_MOST];
    uint32_t tail_len;
} explorebook_test_opened_out;

__attribute__((warn_unused_result)) uint16_t explorebook_test_kind(uint16_t slot);
__attribute__((warn_unused_result)) bool explorebook_test_open(explorebook_test_run *run);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_start(explorebook_test_run *run, uint64_t starts, int64_t sec);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_step_raw(explorebook_test_run *run, const explorebook_test_raw_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_tick(explorebook_test_run *run, uint32_t sec);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_switch(explorebook_test_run *run, const explorebook_test_switch_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_limit(explorebook_test_run *run, const explorebook_test_limit_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_target(explorebook_test_run *run, const explorebook_test_target_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_judged(explorebook_test_run *run, const explorebook_test_judged_args *args);
__attribute__((warn_unused_result)) uint64_t explorebook_test_found(explorebook_test_run *run, const explorebook_test_found_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_found_again(explorebook_test_run *run, const explorebook_test_again_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_checked(explorebook_test_run *run, const explorebook_test_checked_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_close_case(explorebook_test_run *run, const explorebook_test_closed_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_rule_named(explorebook_test_run *run, const explorebook_test_named_args *args);
__attribute__((warn_unused_result)) evtest_rc explorebook_test_rule_said(explorebook_test_run *run, const explorebook_test_said_args *args);
__attribute__((warn_unused_result)) uint64_t explorebook_test_open_simple_case(explorebook_test_run *run, const explorebook_test_simple_case_args *args);
void explorebook_test_promote_rule(explorebook_test_run *run, uint64_t version, const explorebook_rule_ref *ref);
void explorebook_test_fill_digest(uint8_t digest[EXPLORE_DIGEST_BYTES], uint8_t mark);

__attribute__((warn_unused_result)) const explorebook_book *explorebook_test_book(const explorebook_test_run *run);
__attribute__((warn_unused_result)) uint32_t explorebook_test_count_slot(const explorebook_test_run *run, uint16_t slot);
__attribute__((warn_unused_result)) bool explorebook_test_find_slot(const explorebook_test_run *run, explorebook_test_found_event *out);
__attribute__((warn_unused_result)) bool explorebook_test_last_opened(const explorebook_test_run *run, explorebook_test_opened_out *out);
__attribute__((warn_unused_result)) bool explorebook_test_last_paused(const explorebook_test_run *run, ev_head *head, explore_paused *paused);
__attribute__((warn_unused_result)) bool explorebook_test_last_refused(const explorebook_test_run *run, ev_head *head, explore_refused *refused);
__attribute__((warn_unused_result)) bool explorebook_test_last_rule_changed(const explorebook_test_run *run, ev_head *head, explore_rule_changed *changed);
__attribute__((warn_unused_result)) bool explorebook_test_last_case_seen(const explorebook_test_run *run, ev_head *head, explore_case_seen *seen);
__attribute__((warn_unused_result)) bool explorebook_test_last_case_closed(const explorebook_test_run *run, ev_head *head, explore_case_closed *closed);
void explorebook_test_open_base(explorebook_test_run *run, const explorebook_test_target_args *first,
                                const explorebook_test_target_args *second);

#endif
