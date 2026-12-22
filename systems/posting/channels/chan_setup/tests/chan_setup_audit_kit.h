#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_TESTS_CHAN_SETUP_AUDIT_KIT_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_TESTS_CHAN_SETUP_AUDIT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_bench.h"

typedef struct chan_setup_audit_snapshot {
    chan_setup_state owners;
    chan_sync_book sync;
    chan_watch_book watch;
    posting_content_state content;
} chan_setup_audit_snapshot;

static inline void chan_setup_audit_open(ctest_t *test, chan_setup_bench *bench) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, chan_setup_bench_open(bench));
    CHECK_EQ_I64(test, chan_setup_bench_add_person(bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, chan_setup_bench_seed_owners(bench, owners, 1u, 100), EVTEST_OK);
}

static inline void chan_setup_audit_mark(chan_setup_audit_snapshot *out) {
    memcpy(&out->owners, chan_setup_bench_owners(), sizeof out->owners);
    memcpy(&out->sync, chan_setup_bench_sync(), sizeof out->sync);
    memcpy(&out->watch, chan_setup_bench_watch(), sizeof out->watch);
    memcpy(&out->content, chan_setup_bench_content(), sizeof out->content);
}

static inline evtest_rc chan_setup_audit_ask_owner(chan_setup_bench *bench, uint16_t tool, const char *args) {
    chan_setup_bench_call call = {.tool = tool, .caller = 1u, .person = 1u, .args = args};
    return chan_setup_bench_ask(bench, &call);
}

static inline evtest_rc chan_setup_audit_ask_caller(chan_setup_bench *bench, uint16_t tool, uint8_t caller,
                                                    const char *args) {
    chan_setup_bench_call call = {.tool = tool, .caller = caller, .person = 1u, .args = args};
    return chan_setup_bench_ask(bench, &call);
}

static inline evtest_rc chan_setup_audit_ask_person(chan_setup_bench *bench, uint16_t tool, uint32_t person,
                                                    const char *args) {
    chan_setup_bench_call call = {.tool = tool, .caller = 1u, .person = person, .args = args};
    return chan_setup_bench_ask(bench, &call);
}

static inline evtest_rc chan_setup_audit_ask_raw(chan_setup_bench *bench, const call_request *request,
                                                 const char *args) {
    return chan_setup_bench_ask_raw(bench, request, (const unsigned char *)args, (uint32_t)strlen(args));
}

static inline void chan_setup_audit_expect_code(ctest_t *test, chan_setup_bench *bench, uint8_t outcome,
                                                uint8_t reason) {
    channels_setup_audited audit = {0};
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_SETUP_AUDITED), 1u);
    CHECK(test, chan_setup_bench_audit(bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
}

static inline void chan_setup_audit_expect_reply_error(ctest_t *test, chan_setup_bench *bench) {
    CHECK_EQ_U64(test, bench->has_reply, 1u);
    CHECK_EQ_U64(test, bench->reply_error, 1u);
}

static inline void chan_setup_audit_expect_no_tool_events(ctest_t *test, chan_setup_bench *bench) {
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_CALL_REPLY), 1u);
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_SWITCH_SET), 0u);
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_WATCH_CONFIG), 0u);
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_WATCH_UNTIL_SET), 0u);
}

static inline void chan_setup_audit_expect_unchanged(ctest_t *test, const chan_setup_audit_snapshot *before) {
    CHECK_EQ_I64(test, memcmp(chan_setup_bench_owners(), &before->owners,
                              offsetof(chan_setup_state, audit_head)), 0);
    CHECK_EQ_I64(test, memcmp(chan_setup_bench_sync(), &before->sync, sizeof before->sync), 0);
    CHECK_EQ_I64(test, memcmp(chan_setup_bench_watch(), &before->watch, sizeof before->watch), 0);
    CHECK_EQ_I64(test, memcmp(chan_setup_bench_content(), &before->content, sizeof before->content), 0);
}

static inline void chan_setup_audit_expect_invalid(ctest_t *test, chan_setup_bench *bench,
                                                   const chan_setup_audit_snapshot *before) {
    chan_setup_audit_expect_code(test, bench, 4u, 3u);
    chan_setup_audit_expect_reply_error(test, bench);
    chan_setup_audit_expect_no_tool_events(test, bench);
    chan_setup_audit_expect_unchanged(test, before);
}

static inline void chan_setup_audit_expect_refusal(ctest_t *test, chan_setup_bench *bench,
                                                   const chan_setup_audit_snapshot *before, uint8_t reason) {
    chan_setup_audit_expect_code(test, bench, 2u, reason);
    chan_setup_audit_expect_reply_error(test, bench);
    chan_setup_audit_expect_no_tool_events(test, bench);
    chan_setup_audit_expect_unchanged(test, before);
}

static inline void chan_setup_audit_expect_allowed(ctest_t *test, chan_setup_bench *bench, uint8_t setting) {
    channels_setup_audited audit = {0};
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_SETUP_AUDITED), 1u);
    CHECK(test, chan_setup_bench_audit(bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 1u);
    CHECK_EQ_U64(test, audit.reason, 0u);
    CHECK_EQ_U64(test, audit.setting_kind, setting);
    CHECK_EQ_U64(test, bench->has_reply, 1u);
    CHECK_EQ_U64(test, bench->reply_error, 0u);
    CHECK_EQ_U64(test, chan_setup_bench_count(bench, CHANNELS_CALL_REPLY), 1u);
}

static inline void chan_setup_audit_expect_silent(ctest_t *test, chan_setup_bench *bench,
                                                  const chan_setup_audit_snapshot *before) {
    CHECK_EQ_U64(test, bench->has_reply, 0u);
    CHECK_EQ_U64(test, evtest_output_count(&bench->kit.bench), 0u);
    chan_setup_audit_expect_unchanged(test, before);
}

#endif
