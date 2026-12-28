#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_HISTORY_HELPERS_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_HISTORY_HELPERS_H

#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum {
    HISTORY_NOW_S = 1800000000,
    HISTORY_EVENTS = 601,
    HISTORY_NEAR = 580,
    HISTORY_FIRST_END = 150,
    HISTORY_SECOND_END = 300,
    HISTORY_THIRD_END = 450
};

bool history_open(bool with_route);
void history_at(int64_t time_s);
evtest_rc history_set(uint32_t number, int64_t start_utc, uint8_t status, int64_t time_s);
evtest_rc history_details(uint32_t number, const char *text, int64_t price);
bool history_deliver_range(uint32_t first, uint32_t limit);
bool history_posts_of_a_person(void);
bool history_fold_wake(uint32_t after_s, uint32_t from_s);
bool history_cheap_prefix(bool with_route, uint32_t limit);
bool history_play(bool with_route, uint32_t first, uint32_t limit);
bool history_matches_full(bool with_route, uint32_t limit);
void history_part_start(ctest_t *test, bool with_route, uint32_t first, uint32_t limit);
uint32_t history_ticks(uint32_t count);

#endif
