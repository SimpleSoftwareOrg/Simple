#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SINCE_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SINCE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/system/tests/posting_composed_kit.h"

enum { SINCE_CHANNEL = 1, SINCE_DUE_AT = 4000, SINCE_DUE = POSTING_BENCH_START_UTC + SINCE_DUE_AT, SINCE_PAUSE_S = 600 };
enum { SINCE_TURNS = 450, SINCE_STEP_S = 10, SINCE_QUIET = 30, SINCE_NEAR_S = 20 };

static const char SINCE_OLD[] = "https://media.example.test/poster.jpg";
static const char SINCE_OTHER[] = "https://media.example.test/poster/Two_2.jpg";
static const char SINCE_WIDE[] = "https://media.example.test/wide.jpg";
static const char SINCE_THIRD[] = "https://media.example.test/poster/Three_3.jpg";
static const char SINCE_PHOTO[] = "\"photo\":";

__attribute__((warn_unused_result)) uint32_t since_count(const char *needle);
__attribute__((warn_unused_result)) int64_t since_time_of_last(uint16_t kind);
void since_check_asked_from(ctest_t *test, int64_t written_utc);
void since_run(ctest_t *test, uint32_t asks, const char *sent);
void since_wait(ctest_t *test);
__attribute__((warn_unused_result)) int64_t since_open(ctest_t *test, bool is_composed);
void since_list(ctest_t *test, const char *own, const char *wide);
void since_approve_what_was_shown(ctest_t *test, const char *shown);
void since_show(ctest_t *test, char shown[65]);
void since_step_list(ctest_t *test, const char *own);
void since_finish_shown(ctest_t *test, const char *shown, int64_t from_utc);
void since_empty_the_list(ctest_t *test);
void since_run_calls(ctest_t *test, uint64_t *last_go, uint32_t *calls);
void since_reset(void);
void since_give_rights(uint16_t rights);
void since_fail_answers(uint8_t driver);

#endif
