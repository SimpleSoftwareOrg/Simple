#ifndef LIB_MOD_EXPLORE_EXPLOREPLAN_TESTS_EXPLOREPLAN_KIT_H
#define LIB_MOD_EXPLORE_EXPLOREPLAN_TESTS_EXPLOREPLAN_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/explore/exploreplan/exploreplan.h"
#include "lib/rt/evtest/evtest.h"

enum {
    EXPLOREPLAN_TEST_BASE = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS,
    EXPLOREPLAN_TEST_AREA_BYTES = 262144,
    EXPLOREPLAN_TEST_JOURNAL_BYTES = 1048576,
    EXPLOREPLAN_TEST_STEP_BYTES = 65536,
    EXPLOREPLAN_TEST_BUF_BYTES = 2048,
    EXPLOREPLAN_TEST_HIST_BYTES = 262144,
    EXPLOREPLAN_TEST_HIST_MAX = 1536,
    EXPLOREPLAN_TEST_PAGES = 2048
};

typedef struct exploreplan_test_hist_rec {
    ev_head head;
    uint32_t offset;
    uint32_t slot;
} exploreplan_test_hist_rec;

typedef struct exploreplan_test_run {
    evtest_kit kit;
    ev_instance instance;
    ev_subsystem subsystem;
    ev_bind binds[EXPLOREPLAN_BIND_COUNT];
    evtest_need_config need;
    exploreplan_state state;
    exploreplan_state initial;
    exploreplan_scratch scratch;
    unsigned char area[EXPLOREPLAN_TEST_AREA_BYTES];
    unsigned char journal[EXPLOREPLAN_TEST_JOURNAL_BYTES];
    unsigned char buf[EXPLOREPLAN_TEST_BUF_BYTES];
    unsigned char hist[EXPLOREPLAN_TEST_HIST_BYTES];
    exploreplan_test_hist_rec hist_recs[EXPLOREPLAN_TEST_HIST_MAX];
    evstep_page pages[EXPLOREPLAN_TEST_PAGES];
    uint32_t slot_totals[EXPLOREPLAN_BIND_COUNT];
    uint32_t hist_used;
    uint32_t hist_count;
    int64_t now_s;
} exploreplan_test_run;

typedef struct exploreplan_test_told_args {
    uint64_t source;
    uint64_t good_version;
    uint32_t project;
    uint8_t kind;
    uint8_t what;
    uint8_t has_screen;
    uint8_t source_system;
    uint8_t app_mark;
    uint8_t app_sub;
    uint8_t screens_mark;
    const char *name;
} exploreplan_test_told_args;

typedef struct exploreplan_test_tally_args {
    uint64_t version;
    uint64_t steps;
    uint32_t target;
    uint32_t hour;
    uint32_t pieces;
    uint32_t dropped;
    uint32_t fresh;
    uint32_t finds;
    uint32_t dull_pieces;
    uint16_t node;
} exploreplan_test_tally_args;

typedef struct exploreplan_test_rested_args {
    uint64_t version;
    int64_t until_us;
    uint32_t target;
    int32_t code;
    uint16_t node;
    uint16_t failed;
    uint8_t why;
} exploreplan_test_rested_args;

typedef struct exploreplan_test_target_out {
    ev_head head;
    explore_target target;
    char name[EXPLORE_NAME_MOST];
    uint16_t name_len;
} exploreplan_test_target_out;

typedef struct exploreplan_test_raw_args {
    const void *payload;
    uint32_t len;
    int64_t sec;
    uint16_t slot;
} exploreplan_test_raw_args;

typedef struct exploreplan_test_closed_args {
    uint64_t case_num;
    uint64_t version;
    uint64_t cause;
    uint32_t target;
} exploreplan_test_closed_args;

__attribute__((warn_unused_result)) uint16_t exploreplan_test_kind(uint16_t slot);
__attribute__((warn_unused_result)) bool exploreplan_test_open(exploreplan_test_run *run);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_start(exploreplan_test_run *run, uint64_t starts, int64_t sec);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_step_raw(exploreplan_test_run *run, const exploreplan_test_raw_args *args);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_step_us(exploreplan_test_run *run, const exploreplan_test_raw_args *args, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_tick(exploreplan_test_run *run, int64_t sec);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_screens(exploreplan_test_run *run, uint8_t mark);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_told(exploreplan_test_run *run, const exploreplan_test_told_args *args);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_tally(exploreplan_test_run *run, const exploreplan_test_tally_args *args);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_rested(exploreplan_test_run *run, const exploreplan_test_rested_args *args);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_case_opened(exploreplan_test_run *run, uint32_t target, uint64_t version, uint64_t cause);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_case_closed(exploreplan_test_run *run, const exploreplan_test_closed_args *args);
__attribute__((warn_unused_result)) evtest_rc exploreplan_test_switch(exploreplan_test_run *run, uint32_t target, uint8_t is_on, uint8_t caller);
void exploreplan_test_digest(uint8_t digest[EXPLORE_DIGEST_BYTES], uint8_t mark, uint8_t sub);
__attribute__((warn_unused_result)) const exploreplan_book *exploreplan_test_book(const exploreplan_test_run *run);
__attribute__((warn_unused_result)) uint32_t exploreplan_test_count_slot(const exploreplan_test_run *run, uint16_t slot);
__attribute__((warn_unused_result)) bool exploreplan_test_last_target(const exploreplan_test_run *run, exploreplan_test_target_out *out);
__attribute__((warn_unused_result)) bool exploreplan_test_last_refused(const exploreplan_test_run *run, ev_head *head, explore_refused *refused);
__attribute__((warn_unused_result)) uint32_t exploreplan_test_records(const exploreplan_test_run *run, uint64_t version, uint8_t is_on);
void exploreplan_test_format_name(char *buf, uint32_t index);

#endif
