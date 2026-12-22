#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

static sources_setup_bench src_acc_bench;
static char src_acc_reply[512];

static bool sources_setup_acc_call(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    sources_setup_call_spec spec = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return sources_setup_bench_call(&src_acc_bench, &spec);
}

static bool sources_setup_acc_seed(void) {
    if (!sources_setup_bench_open(&src_acc_bench)) return false;
    if (!sources_setup_bench_seed_owner(&src_acc_bench, "owner-src@example.invalid")) return false;
    if (!sources_setup_bench_add_person(&src_acc_bench, 1, "Owner One", "owner-src@example.invalid")) return false;
    if (!sources_setup_bench_add_person(&src_acc_bench, 2, "Staff Two", "staff-src@example.invalid")) return false;
    if (!sources_setup_bench_add_person(&src_acc_bench, 3, "Gone Three", "gone-src@example.invalid")) return false;
    return sources_setup_bench_remove_person(&src_acc_bench, 3);
}

static void t_sources_non_owners_refused_on_every_tool(ctest_t *test) {
    call_reply fixed;
    sources_setup_viewed viewed;
    CHECK(test, sources_setup_acc_seed());
    for (uint16_t tool = 2; tool <= 5; tool++) {
        CHECK(test, sources_setup_acc_call(1, 2, tool, "{}"));
        CHECK(test, sources_setup_bench_last_reply(&fixed, src_acc_reply, sizeof src_acc_reply));
        CHECK_EQ_U64(test, fixed.is_error, 1);
        CHECK_EQ_STR(test, src_acc_reply, "Refused: owner access is required.\n");
        CHECK_EQ_U64(test, sources_setup_bench_viewed_count(), 1);
        CHECK(test, sources_setup_bench_last_viewed(&viewed));
        CHECK_EQ_U64(test, viewed.outcome, 2);
        CHECK_EQ_U64(test, viewed.action, (uint64_t)(tool - 1));
        CHECK(test, sources_setup_acc_call(2, 1, tool, "{}"));
        CHECK(test, sources_setup_bench_last_reply(&fixed, src_acc_reply, sizeof src_acc_reply));
        CHECK_EQ_STR(test, src_acc_reply, "Refused: caller not permitted.\n");
        CHECK(test, sources_setup_acc_call(1, 3, tool, "{}"));
        CHECK(test, sources_setup_bench_last_reply(&fixed, src_acc_reply, sizeof src_acc_reply));
        CHECK_EQ_STR(test, src_acc_reply, "Refused: caller not permitted.\n");
    }
    CHECK_EQ_U64(test, sources_setup_audit_held(sources_setup_bench_audit(), true), 12);
    CHECK_EQ_U64(test, sources_setup_audit_held(sources_setup_bench_audit(), false), 0);
}

static void t_sources_refused_audit_folds_after_64_rows(ctest_t *test) {
    const sources_setup_audit_row *newest;
    CHECK(test, sources_setup_acc_seed());
    for (uint32_t step = 0; step < 68; step++) {
        CHECK(test, sources_setup_acc_call(1, 2, 2, "{}"));
    }
    CHECK_EQ_U64(test, sources_setup_audit_held(sources_setup_bench_audit(), true), 65);
    newest = sources_setup_audit_newest(sources_setup_bench_audit(), true, 0);
    CHECK(test, newest != NULL);
    CHECK_EQ_U64(test, newest->rest, 1);
    CHECK_EQ_U64(test, newest->calls, 4);
}

static void t_sources_refused_audit_folds_across_callers_same_day(ctest_t *test) {
    const sources_setup_audit_row *newest;
    CHECK(test, sources_setup_acc_seed());
    for (uint32_t step = 0; step < 64; step++) {
        CHECK(test, sources_setup_acc_call(1, 2, 2, "{}"));
    }
    CHECK_EQ_U64(test, sources_setup_audit_held(sources_setup_bench_audit(), true), 64);
    CHECK(test, sources_setup_acc_call(2, 2, 2, "{}"));
    CHECK_EQ_U64(test, sources_setup_audit_held(sources_setup_bench_audit(), true), 65);
    newest = sources_setup_audit_newest(sources_setup_bench_audit(), true, 0);
    CHECK(test, newest != NULL);
    CHECK_EQ_U64(test, newest->rest, 1);
    CHECK_EQ_U64(test, newest->calls, 1);
    CHECK_EQ_U64(test, newest->caller, 2);
}

static void t_sources_tools_outside_range_ignored(ctest_t *test) {
    CHECK(test, sources_setup_acc_seed());
    CHECK(test, sources_setup_acc_call(1, 1, 0, "{}"));
    CHECK_EQ_U64(test, sources_setup_bench_viewed_count(), 0);
    CHECK(test, sources_setup_acc_call(1, 1, 1, "{}"));
    CHECK_EQ_U64(test, sources_setup_bench_viewed_count(), 0);
    CHECK(test, sources_setup_acc_call(1, 1, 6, "{}"));
    CHECK_EQ_U64(test, sources_setup_bench_viewed_count(), 0);
}

CTEST_SUITE("sources_setup_access",
            {"sources_non_owners_refused_on_every_tool", t_sources_non_owners_refused_on_every_tool},
            {"sources_refused_audit_folds_after_64_rows", t_sources_refused_audit_folds_after_64_rows},
            {"sources_refused_audit_folds_across_callers_same_day",
             t_sources_refused_audit_folds_across_callers_same_day},
            {"sources_tools_outside_range_ignored", t_sources_tools_outside_range_ignored})
