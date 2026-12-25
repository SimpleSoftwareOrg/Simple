#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench inbox_setup_audit_audit_bench;

static bool inbox_setup_audit_audit_seed(void) {
    if (!inbox_setup_bench_open(&inbox_setup_audit_audit_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&inbox_setup_audit_audit_bench, "owner-fake@example.invalid")) return false;
    return inbox_setup_bench_add_person(&inbox_setup_audit_audit_bench, 1, "Owner One",
                                        "owner-fake@example.invalid");
}

static bool inbox_setup_audit_audit_call_as(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    inbox_setup_call_spec call = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return inbox_setup_bench_call(&inbox_setup_audit_audit_bench, &call);
}

static void inbox_setup_audit_audit_allowed_calls(ctest_t *test, uint32_t count, int64_t start_us) {
    for (uint32_t index = 0; index < count; index++) {
        inbox_setup_audit_audit_bench.time_us = start_us + (int64_t)index * 1000LL;
        CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{}"));
    }
}

static void inbox_setup_audit_audit_refused_days(ctest_t *test, uint32_t days, int64_t start_us) {
    for (uint32_t day = 0; day < days; day++) {
        for (uint32_t row = 0; row < 64U; row++) {
            inbox_setup_audit_audit_bench.time_us =
                start_us + (int64_t)day * 86400000000LL + (int64_t)row * 1000LL;
            CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
        }
    }
}

static bool inbox_setup_audit_audit_all_rest(uint32_t count, uint8_t want) {
    const inbox_setup_audit_book *audit = inbox_setup_bench_audit();
    for (uint32_t back = 0; back < count; back++) {
        const inbox_setup_audit_row *row = inbox_setup_audit_newest(audit, true, back);
        if (row == NULL || row->rest != want) return false;
    }
    return true;
}

static mail_setup_viewed inbox_setup_audit_audit_viewed(uint8_t outcome, uint8_t action, uint8_t caller,
                                                        uint8_t reserved) {
    mail_setup_viewed viewed;
    memset(&viewed, 0, sizeof viewed);
    viewed.conn = 7U;
    memset(viewed.thread_id, 0x22, sizeof viewed.thread_id);
    viewed.person = 1U;
    viewed.items = 2U;
    viewed.action = action;
    viewed.outcome = outcome;
    viewed.caller = caller;
    viewed.reserved[0] = reserved;
    return viewed;
}

static void inbox_setup_audit_t_audit_allowed_ring_2048_and_wrap(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    int64_t start_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_seed());
    inbox_setup_audit_audit_allowed_calls(test, 2048U, start_us);
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, false), 2048);
    CHECK_EQ_U64(test, audit->allowed_total, 2048);
    CHECK_EQ_U64(test, audit->allowed_older, 0);
    CHECK_EQ_U64(test, audit->allowed_next, 0);
    row = inbox_setup_audit_newest(audit, false, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_I64(test, row->time_us, start_us + 2047LL * 1000LL);
    row = inbox_setup_audit_newest(audit, false, 2047);
    CHECK(test, row != NULL);
    CHECK_EQ_I64(test, row->time_us, start_us);
    CHECK(test, inbox_setup_audit_newest(audit, false, 2048) == NULL);
    inbox_setup_audit_audit_bench.time_us = start_us + 2048LL * 1000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, false), 2048);
    CHECK_EQ_U64(test, audit->allowed_total, 2049);
    CHECK_EQ_U64(test, audit->allowed_older, 1);
    CHECK_EQ_U64(test, audit->allowed_next, 1);
    row = inbox_setup_audit_newest(audit, false, 0);
    CHECK_EQ_I64(test, row->time_us, start_us + 2048LL * 1000LL);
    row = inbox_setup_audit_newest(audit, false, 2047);
    CHECK_EQ_I64(test, row->time_us, start_us + 1000LL);
}

static void inbox_setup_audit_t_audit_refused_ring_2048_and_wrap(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    int64_t start_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_seed());
    inbox_setup_audit_audit_refused_days(test, 32U, start_us);
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 2048);
    CHECK_EQ_U64(test, audit->refused_total, 2048);
    CHECK_EQ_U64(test, audit->refused_older, 0);
    CHECK_EQ_U64(test, audit->refused_next, 0);
    CHECK(test, inbox_setup_audit_audit_all_rest(2048U, 0U));
    inbox_setup_audit_audit_bench.time_us = start_us + 32LL * 86400000000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 2048);
    CHECK_EQ_U64(test, audit->refused_total, 2049);
    CHECK_EQ_U64(test, audit->refused_older, 1);
    CHECK_EQ_U64(test, audit->refused_next, 1);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_I64(test, row->time_us, start_us + 32LL * 86400000000LL);
    row = inbox_setup_audit_newest(audit, true, 2047);
    CHECK(test, row != NULL);
    CHECK_EQ_I64(test, row->time_us, start_us + 1000LL);
}

static void inbox_setup_audit_t_audit_refused_cap_64_and_rest_row(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    int64_t start_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_seed());
    inbox_setup_audit_audit_refused_days(test, 1U, start_us);
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 64);
    CHECK(test, inbox_setup_audit_audit_all_rest(64U, 0U));
    inbox_setup_audit_audit_bench.time_us = start_us + 64LL * 1000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 65);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->rest, 1);
    CHECK_EQ_U64(test, row->calls, 1);
    CHECK_EQ_U64(test, row->action, 0);
    CHECK_EQ_U64(test, row->items, 0);
    CHECK_EQ_U64(test, row->thread_id[0], 0);
    CHECK_EQ_I64(test, row->time_us, start_us + 64LL * 1000LL);
    inbox_setup_audit_audit_bench.time_us = start_us + 65LL * 1000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 65);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK_EQ_U64(test, row->rest, 1);
    CHECK_EQ_U64(test, row->calls, 2);
    CHECK_EQ_I64(test, row->time_us, start_us + 65LL * 1000LL);
}

static void inbox_setup_audit_t_audit_refused_cap_resets_next_day(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    int64_t start_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_seed());
    inbox_setup_audit_audit_refused_days(test, 1U, start_us);
    inbox_setup_audit_audit_bench.time_us = start_us + 64LL * 2000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    inbox_setup_audit_audit_bench.time_us = start_us + 86400000000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 66);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->rest, 0);
    CHECK_EQ_U64(test, row->calls, 1);
    CHECK_EQ_I64(test, row->day, 20486);
}

static void inbox_setup_audit_t_audit_refused_cap_folds_per_person_across_callers(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    int64_t start_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_seed());
    inbox_setup_audit_audit_refused_days(test, 1U, start_us);
    inbox_setup_audit_audit_bench.time_us = start_us + 64LL * 1000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(CALL_CALLER_READER, 1U, 11U, "{}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 65);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->rest, 1);
    CHECK_EQ_U64(test, row->calls, 1);
    CHECK_EQ_U64(test, row->caller, CALL_CALLER_READER);
    CHECK_EQ_U64(test, row->outcome, MAIL_INBOX_AUDIT_REFUSED);
    CHECK_EQ_U64(test, row->action, 0);
    CHECK_EQ_U64(test, row->items, 0);
    CHECK_EQ_U64(test, row->thread_id[0], 0);
    inbox_setup_audit_audit_bench.time_us = start_us + 65LL * 1000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 65);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->rest, 1);
    CHECK_EQ_U64(test, row->calls, 2);
    CHECK_EQ_U64(test, row->caller, CALL_CALLER_READER);
}

static void inbox_setup_audit_t_audit_allowed_and_refused_rings_split(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    int64_t start_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_seed());
    inbox_setup_audit_audit_bench.time_us = start_us;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{}"));
    inbox_setup_audit_audit_refused_days(test, 1U, start_us + 1000LL);
    inbox_setup_audit_audit_bench.time_us = start_us + 1000LL + 64LL * 1000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{\"channel\":0}"));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, false), 1);
    CHECK_EQ_U64(test, inbox_setup_audit_held(audit, true), 65);
    row = inbox_setup_audit_newest(audit, false, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->outcome, MAIL_INBOX_AUDIT_ALLOWED);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->rest, 1);
    CHECK_EQ_U64(test, row->calls, 1);
}

static void inbox_setup_audit_t_audit_viewed_outcome_zero_and_five_dropped(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_audit_seed());
    viewed = inbox_setup_audit_audit_viewed(0U, 1U, 1U, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    viewed = inbox_setup_audit_audit_viewed(5U, 1U, 1U, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void inbox_setup_audit_t_audit_viewed_action_above_six_dropped(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    mail_setup_viewed viewed = inbox_setup_audit_audit_viewed(1U, 7U, 1U, 0U);
    CHECK(test, inbox_setup_audit_audit_seed());
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void inbox_setup_audit_t_audit_viewed_caller_zero_and_six_dropped(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_audit_seed());
    viewed = inbox_setup_audit_audit_viewed(1U, 1U, 0U, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    viewed = inbox_setup_audit_audit_viewed(1U, 1U, 6U, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void inbox_setup_audit_t_audit_viewed_workers_kept(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_audit_seed());
    viewed = inbox_setup_audit_audit_viewed(1U, 1U, 4U, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    viewed = inbox_setup_audit_audit_viewed(1U, 1U, 5U, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, audit->allowed_total, 2);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void inbox_setup_audit_t_audit_viewed_reserved_nonzero_rejected(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    mail_setup_viewed viewed = inbox_setup_audit_audit_viewed(1U, 1U, 1U, 1U);
    CHECK(test, inbox_setup_audit_audit_seed());
    CHECK(test, !inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, audit->allowed_total, 0);
    CHECK_EQ_U64(test, audit->refused_total, 0);
}

static void inbox_setup_audit_t_audit_viewed_valid_boundaries_accepted(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    const inbox_setup_audit_row *row;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_audit_seed());
    viewed = inbox_setup_audit_audit_viewed(MAIL_INBOX_AUDIT_ALLOWED, MAIL_SETUP_ACTION_ERASE_THREAD,
                                            CALL_CALLER_LOGGED, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    viewed = inbox_setup_audit_audit_viewed(MAIL_INBOX_AUDIT_INVALID, MAIL_SETUP_ACTION_NONE,
                                            CALL_CALLER_READER, 0U);
    CHECK(test, inbox_setup_audit_fold_viewed(&inbox_setup_audit_audit_bench, &viewed));
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, audit->allowed_total, 1);
    CHECK_EQ_U64(test, audit->refused_total, 1);
    row = inbox_setup_audit_newest(audit, false, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->action, MAIL_SETUP_ACTION_ERASE_THREAD);
    CHECK_EQ_U64(test, row->caller, CALL_CALLER_LOGGED);
    CHECK_EQ_U64(test, row->items, 2);
    row = inbox_setup_audit_newest(audit, true, 0);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->outcome, MAIL_INBOX_AUDIT_INVALID);
    CHECK_EQ_U64(test, row->caller, CALL_CALLER_READER);
}

static void inbox_setup_audit_t_audit_public_helpers_null_and_bounds(ctest_t *test) {
    const inbox_setup_audit_book *audit;
    CHECK(test, inbox_setup_audit_audit_seed());
    audit = inbox_setup_bench_audit();
    CHECK_EQ_U64(test, inbox_setup_audit_held(NULL, false), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_held(NULL, true), 0);
    CHECK(test, inbox_setup_audit_newest(NULL, false, 0) == NULL);
    CHECK(test, inbox_setup_audit_newest(audit, false, 0) == NULL);
    CHECK(test, inbox_setup_audit_newest(audit, true, 0) == NULL);
    inbox_setup_audit_audit_bench.time_us = 1769940000000000LL;
    CHECK(test, inbox_setup_audit_audit_call_as(1U, 1U, 11U, "{}"));
    audit = inbox_setup_bench_audit();
    CHECK(test, inbox_setup_audit_newest(audit, false, 0) != NULL);
    CHECK(test, inbox_setup_audit_newest(audit, false, 1) == NULL);
    CHECK(test, inbox_setup_audit_newest(audit, true, 0) == NULL);
}

CTEST_SUITE("inbox_setup_audit_audit",
            {"audit_allowed_ring_2048_and_wrap", inbox_setup_audit_t_audit_allowed_ring_2048_and_wrap},
            {"audit_refused_ring_2048_and_wrap", inbox_setup_audit_t_audit_refused_ring_2048_and_wrap},
            {"audit_refused_cap_64_and_rest_row", inbox_setup_audit_t_audit_refused_cap_64_and_rest_row},
            {"audit_refused_cap_resets_next_day", inbox_setup_audit_t_audit_refused_cap_resets_next_day},
            {"audit_refused_cap_folds_per_person_across_callers",
             inbox_setup_audit_t_audit_refused_cap_folds_per_person_across_callers},
            {"audit_allowed_and_refused_rings_split", inbox_setup_audit_t_audit_allowed_and_refused_rings_split},
            {"audit_viewed_outcome_zero_and_five_dropped", inbox_setup_audit_t_audit_viewed_outcome_zero_and_five_dropped},
            {"audit_viewed_action_above_six_dropped", inbox_setup_audit_t_audit_viewed_action_above_six_dropped},
            {"audit_viewed_caller_zero_and_six_dropped", inbox_setup_audit_t_audit_viewed_caller_zero_and_six_dropped},
            {"audit_viewed_workers_kept", inbox_setup_audit_t_audit_viewed_workers_kept},
            {"audit_viewed_reserved_nonzero_rejected", inbox_setup_audit_t_audit_viewed_reserved_nonzero_rejected},
            {"audit_viewed_valid_boundaries_accepted", inbox_setup_audit_t_audit_viewed_valid_boundaries_accepted},
            {"audit_public_helpers_null_and_bounds", inbox_setup_audit_t_audit_public_helpers_null_and_bounds})
