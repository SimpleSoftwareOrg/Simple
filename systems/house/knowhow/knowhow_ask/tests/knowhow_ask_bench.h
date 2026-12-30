#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_TESTS_KNOWHOW_ASK_BENCH_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_TESTS_KNOWHOW_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { BENCH_SYSTEM = 6, BENCH_SLOT = 1, BENCH_CONN = 77, BENCH_STARTS = 3, BENCH_TAIL_MAX = 65472 };

enum { BENCH_OWNER = 1, BENCH_STAFF = 2, BENCH_GONE = 3, BENCH_STRANGER = 9 };

extern const int64_t bench_time_us;

__attribute__((warn_unused_result)) bool knowhow_ask_bench_reset(void);
void bench_at(int64_t time_us);
__attribute__((warn_unused_result)) const knowhow_book *knowhow_ask_bench_book(void);
__attribute__((warn_unused_result)) const knowhow_text *bench_text(void);
__attribute__((warn_unused_result)) const knowhow_receipts *bench_receipts(void);
__attribute__((warn_unused_result)) const house_roles_book *bench_roles(void);
__attribute__((warn_unused_result)) evtest_rc knowhow_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) evtest_rc knowhow_ask_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) evtest_rc knowhow_ask_bench_ask_as(uint16_t tool, uint32_t person, const char *arguments);
__attribute__((warn_unused_result)) evtest_rc knowhow_ask_bench_ask(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) evtest_rc knowhow_ask_bench_deliver(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t knowhow_ask_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t knowhow_ask_bench_output_kind(uint32_t index);
__attribute__((warn_unused_result)) bool knowhow_ask_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes);
__attribute__((warn_unused_result)) const char *knowhow_ask_bench_reply(bool *is_error);
__attribute__((warn_unused_result)) bool knowhow_ask_bench_answer_is(uint16_t tool, const char *arguments, const char *text);
__attribute__((warn_unused_result)) bool knowhow_ask_bench_refused_is(uint16_t tool, uint32_t person, const char *arguments, const char *text);
__attribute__((warn_unused_result)) bool bench_done_is(uint16_t tool, uint32_t person, const char *arguments, const char *text);
__attribute__((warn_unused_result)) bool bench_preset_receipts(const knowhow_receipts *receipts);
__attribute__((warn_unused_result)) evtest_rc knowhow_ask_bench_fold_outputs(void);
__attribute__((warn_unused_result)) uint32_t bench_create(const char *arguments);
__attribute__((warn_unused_result)) evtest_rc bench_store(uint8_t outcome);
__attribute__((warn_unused_result)) evtest_rc bench_wanted(void);
__attribute__((warn_unused_result)) uint32_t knowhow_ask_bench_length(const char *text);
__attribute__((warn_unused_result)) bool knowhow_ask_bench_preset(const knowhow_keep_state *state);
__attribute__((warn_unused_result)) uint32_t bench_change(uint16_t tool, const char *arguments);
__attribute__((warn_unused_result)) uint32_t bench_number_after(const char *text, const char *label);
__attribute__((warn_unused_result)) uint32_t bench_text_reads(void);
__attribute__((warn_unused_result)) uint32_t bench_comparisons(void);

#endif
