#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_AUDIT_HELPERS_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_TESTS_DRAFTING_AUDIT_HELPERS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/drafting.h"

typedef struct drafting_audit_case {
    uint16_t kind;
    uint32_t len;
    const void *payload;
} drafting_audit_case;

void drafting_audit_snapshot(const drafting_state *state);
bool drafting_audit_state_equal(const drafting_state *state);
bool drafting_audit_state_only_unapplied(const drafting_state *state);
bool drafting_audit_fold_raw(drafting_state *state, uint16_t kind, uint32_t len, const void *payload);
void drafting_audit_drop(ctest_t *test, drafting_state *state, const drafting_audit_case *event);
void drafting_audit_unhandled(ctest_t *test, drafting_state *state, const drafting_audit_case *event);
void drafting_audit_accept(ctest_t *test, drafting_state *state, const drafting_audit_case *event);
void drafting_audit_bench_open(ctest_t *test);
void drafting_audit_expect_bench_dropped(ctest_t *test, uint16_t kind, const void *payload, uint32_t len);
void drafting_audit_expect_bench_layout_refused(ctest_t *test, uint16_t kind, const void *payload, uint32_t len);
void drafting_audit_fill_id(uint8_t out[16], uint32_t number);
void drafting_audit_fill_bytes(char *out, size_t len, char value);

#endif
