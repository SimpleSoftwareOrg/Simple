#ifndef SYSTEMS_HOUSE_CASES_CASES_ASK_TESTS_CASES_ASK_BENCH_H
#define SYSTEMS_HOUSE_CASES_CASES_ASK_TESTS_CASES_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/house/cases/cases_ask/cases_ask.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"

enum { ASK_BENCH_SYSTEM = 6, ASK_BENCH_SLOT = 2, ASK_BENCH_CONN = 77, ASK_BENCH_STARTS = 3, ASK_BENCH_TAIL_MAX = 65472 };

enum { ASK_BENCH_OWNER = 1, ASK_BENCH_STAFF = 2, ASK_BENCH_GONE = 3, ASK_BENCH_OTHER = 4, ASK_BENCH_STRANGER = 9 };

extern const int64_t ask_bench_time_us;

bool ask_bench_reset(void);
void ask_bench_at(int64_t time_us);
const cases_book *ask_bench_book(void);
const cases_text *ask_bench_text(void);
evtest_rc ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
evtest_rc ask_bench_ask_as(uint16_t tool, uint32_t person, const char *arguments);
uint32_t ask_bench_outputs(void);
uint16_t ask_bench_output_kind(uint32_t index);
bool ask_bench_output_of(uint16_t kind, const unsigned char **payload, uint32_t *bytes);
const char *ask_bench_reply(bool *is_error);
bool ask_bench_viewed(cases_viewed *seen);
bool ask_bench_answer_is(uint16_t tool, uint32_t person, const char *arguments, const char *text);
bool ask_bench_refused_is(uint16_t tool, uint32_t person, const char *arguments, const char *text);
bool ask_bench_seen_is(uint8_t action, uint8_t outcome, uint32_t case_id, uint16_t items);
evtest_rc ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
evtest_rc ask_bench_fold_outputs(void);
uint32_t ask_bench_open(const char *arguments);
uint32_t ask_bench_length(const char *text);
bool ask_bench_preset(const cases_keep_state *state);
uint32_t ask_bench_number_after(const char *text, const char *label);
const char *ask_bench_join(const char *head, uint32_t number, const char *tail);
const char *ask_bench_more(uint32_t number, const char *tail);
bool ask_bench_preset_file(const cases_file_state *state);
const cases_people *ask_bench_people(void);
const cases_entries *ask_bench_entries(void);
const cases_actions *ask_bench_actions(void);
uint32_t ask_bench_count_of(uint16_t kind);
bool ask_bench_did(uint16_t tool, uint32_t person, const char *arguments);
const char *ask_bench_fill(const char *pattern, uint32_t first, uint32_t second);

#endif
