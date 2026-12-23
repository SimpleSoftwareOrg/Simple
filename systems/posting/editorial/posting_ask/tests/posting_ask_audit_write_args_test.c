#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static const char POSTING_ASK_AUDIT_WRITE_ID[] = "10000000000000000000000000000001";
static const char POSTING_ASK_AUDIT_WRITE_MISSING_ID[] = "10000000000000000000000000000063";
static char posting_ask_audit_write_long_args[640];
static const char POSTING_ASK_AUDIT_WRITE_HASH[] =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

static void posting_ask_audit_write_setup(ctest_t *test) {
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
}

static void posting_ask_audit_write_seed(ctest_t *test, uint32_t num, const char *text,
                                         uint8_t hash[EDITORIAL_HASH_BYTES]) {
    posting_ask_bench_post_spec spec = {.num = num, .channel = 1u,
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + 100, .text = text};
    CHECK(test, posting_ask_bench_seed_post(&spec, hash));
}

static void posting_ask_audit_args_refused(ctest_t *test, uint16_t tool, const char *const *cases, uint32_t count) {
    posting_ask_audit_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    for (uint32_t idx = 0u; idx < count; idx++) {
        call.args = cases[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_approve_args_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{}",
        "{\"post_id\":\"10000000000000000000000000000001\"}",
        "{\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"post_id\":7,\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"post_id\":true,\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"post_id\":null,\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"post_id\":[],\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"post_id\":{},\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":7}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":true}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":null}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":[]}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":{}}"
    };
    posting_ask_audit_write_setup(test);
    posting_ask_audit_args_refused(test, POSTING_TOOL_APPROVE, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_approve_hex_refused(ctest_t *test) {
    static const char *const bad_hash[] = {
        "", "0000000000000000000000000000000000000000000000000000000000000000",
        "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaag"
    };
    char args[256];
    char identifier[40];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_write_setup(test);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"bad\",\"content_hash\":\"%s\"}",
                   POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    identifier[31] = '\0';
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", identifier,
                   POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   POSTING_ASK_AUDIT_WRITE_ID, "0000000000000000000000000000000000000000000000000000000000000000");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    for (uint32_t idx = 0u; idx < sizeof bad_hash / sizeof bad_hash[0]; idx++) {
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                       POSTING_ASK_AUDIT_WRITE_ID, bad_hash[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_approve_keys_refused(ctest_t *test) {
    char args[256];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_write_setup(test);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"content_hash\":\"%s\",\"extra\":1}",
                   POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args,
                   "{\"post_id\":\"%s\",\"content_hash\":\"%s\",\"content_hash\":\"%s\"}",
                   POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_HASH, POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                   POSTING_ASK_AUDIT_WRITE_MISSING_ID, POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
}

static void t_posting_ask_audit_period_args_refused(ctest_t *test) {
    static const char *const period_cases[] = {
        "{}", "{\"to_utc\":1,\"items\":[]}", "{\"from_utc\":1,\"items\":[]}",
        "{\"from_utc\":\"1\",\"to_utc\":2,\"items\":[]}", "{\"from_utc\":1,\"to_utc\":true,\"items\":[]}",
        "{\"from_utc\":1,\"to_utc\":null,\"items\":[]}", "{\"from_utc\":1,\"to_utc\":[],\"items\":[]}",
        "{\"from_utc\":1,\"to_utc\":{},\"items\":[]}", "{\"from_utc\":1.5,\"to_utc\":2,\"items\":[]}",
        "{\"from_utc\":1,\"to_utc\":1e2,\"items\":[]}",
        "{\"from_utc\":-9223372036854775809,\"to_utc\":2,\"items\":[]}",
        "{\"from_utc\":1,\"to_utc\":9223372036854775808,\"items\":[]}",
        "{\"from_utc\":10,\"to_utc\":5,\"items\":[]}",
        "{\"from_utc\":1,\"to_utc\":2,\"items\":7}", "{\"from_utc\":1,\"to_utc\":2,\"items\":\"x\"}",
        "{\"from_utc\":1,\"to_utc\":2,\"items\":null}", "{\"from_utc\":1,\"to_utc\":2,\"items\":{}}",
        "{\"from_utc\":1,\"to_utc\":2,\"items\":[] ,\"extra\":1}",
        "{\"from_utc\":1,\"to_utc\":2,\"from_utc\":3,\"items\":[]}"
    };
    static const uint8_t reasons[] = {
        43u, 43u, 43u, 43u, 43u, 43u, 43u, 43u, 43u, 43u, 43u, 43u, 43u,
        35u, 35u, 35u, 35u, 43u, 35u
    };
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_write_setup(test);
    for (uint32_t idx = 0u; idx < sizeof period_cases / sizeof period_cases[0]; idx++) {
        call.args = period_cases[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, reasons[idx]);
    }
}

static void posting_ask_audit_period_items_refused(ctest_t *test, const char *items) {
    static char args[320];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = args};
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":2,\"items\":%s}", items);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_period_items_refused_cases(ctest_t *test) {
    static const char *const simple_items[] = {"[7]", "[[]]", "[null]", "[{}]",
                                                "[{\"post_id\":\"10000000000000000000000000000001\"}]",
                                                "[{\"content_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}]",
                                                "[{\"post_id\":7,\"content_hash\":\"x\"}]",
                                                "[{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":7}]",
                                                "[{\"post_id\":\"bad\",\"content_hash\":\"x\"}]",
                                                "[{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":\"bad\"}]",
                                                "[{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":\"x\",\"extra\":1}]"};
    static char duplicate_items[320];
    posting_ask_audit_write_setup(test);
    for (uint32_t idx = 0u; idx < sizeof simple_items / sizeof simple_items[0]; idx++) {
        posting_ask_audit_period_items_refused(test, simple_items[idx]);
    }
    (void)snprintf(duplicate_items, sizeof duplicate_items,
                   "[{\"post_id\":\"%s\",\"content_hash\":\"%s\"},{\"post_id\":\"%s\",\"content_hash\":\"%s\"}]",
                   POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_HASH,
                   POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_HASH);
    posting_ask_audit_period_items_refused(test, duplicate_items);
    posting_ask_audit_period_items_refused(test,
        "[{\"post_id\":\"10000000000000000000000000000001\",\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":\"x\"}]");
    posting_ask_audit_period_items_refused(test,
        "[{\"post_id\":\"10000000000000000000000000000001\",\"content_hash\":\"x\",\"content_hash\":\"y\"}]");
}

static void posting_ask_audit_period_build_items(char *out, size_t cap, uint32_t count) {
    size_t used = (size_t)snprintf(out, cap, "[");
    char identifier[33];
    for (uint32_t num = 1u; num <= count; num++) {
        posting_ask_audit_id_hex(0x10u, num, identifier);
        used += (size_t)snprintf(out + used, cap - used, "%s{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                                num > 1u ? "," : "", identifier, POSTING_ASK_AUDIT_WRITE_HASH);
    }
    (void)snprintf(out + used, cap - used, "]");
}

static void t_posting_ask_audit_period_count_64_and_65(ctest_t *test) {
    static char items[16384];
    static char args[16384];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = args};
    posting_ask_audit_write_setup(test);
    posting_ask_audit_period_build_items(items, sizeof items, 64u);
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":2,\"items\":%s}", items);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_POST_NOT_FOUND);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->refused_count, 64u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 0u);
    posting_ask_audit_period_build_items(items, sizeof items, 65u);
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":2,\"items\":%s}", items);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_TOO_MANY_PAIRS);
}

static void t_posting_ask_audit_period_empty_items_accepted(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE_PERIOD, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"from_utc\":1,\"to_utc\":2,\"items\":[]}"};
    posting_ask_audit_write_setup(test);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->refused_count, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    call.args = "{\"from_utc\":-9223372036854775808,\"to_utc\":9223372036854775807,\"items\":[]}";
    posting_ask_audit_ok(test, &call);
}

static void posting_ask_audit_note_args(ctest_t *test, uint16_t tool, const char *const *cases, uint32_t count) {
    posting_ask_audit_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    for (uint32_t idx = 0u; idx < count; idx++) {
        call.args = cases[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_note_post_id_refused(ctest_t *test) {
    static const char *const cases[] = {"{}", "{\"reason_code\":2}", "{\"note\":\"x\"}", "{\"post_id\":7}",
                                        "{\"post_id\":true}", "{\"post_id\":null}", "{\"post_id\":[]}",
                                        "{\"post_id\":{}}", "{\"post_id\":\"bad\"}", "{\"post_id\":\"00000000000000000000000000000000\"}",
                                        "{\"post_id\":\"1000000000000000000000000000000A\"}"};
    posting_ask_audit_write_setup(test);
    posting_ask_audit_note_args(test, POSTING_TOOL_REJECT, cases, sizeof cases / sizeof cases[0]);
    posting_ask_audit_note_args(test, POSTING_TOOL_WITHDRAW, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_note_reason_refused(ctest_t *test) {
    static const char *const values[] = {"0", "5", "-1", "\"1\"", "true", "null", "[]", "{}", "1.5", "1e2"};
    char args[160];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_REJECT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_write_setup(test);
    for (uint32_t tool_idx = 0u; tool_idx < 2u; tool_idx++) {
        call.tool = tool_idx == 0u ? POSTING_TOOL_REJECT : POSTING_TOOL_WITHDRAW;
        for (uint32_t idx = 0u; idx < sizeof values / sizeof values[0]; idx++) {
            (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"reason_code\":%s}",
                           POSTING_ASK_AUDIT_WRITE_ID, values[idx]);
            posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        }
    }
}

static void t_posting_ask_audit_note_reason_accepted(ctest_t *test) {
    static const char *const fragments[] = {",\"reason_code\":1", ",\"reason_code\":4", ""};
    static const uint8_t expected[] = {1u, 4u, 1u};
    char args[160];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_REJECT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_write_seed(test, 1u, "Draft body", hash);
    posting_ask_audit_snapshot();
    for (uint32_t tool_idx = 0u; tool_idx < 2u; tool_idx++) {
        call.tool = tool_idx == 0u ? POSTING_TOOL_REJECT : POSTING_TOOL_WITHDRAW;
        for (uint32_t idx = 0u; idx < sizeof fragments / sizeof fragments[0]; idx++) {
            (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", POSTING_ASK_AUDIT_WRITE_ID, fragments[idx]);
            posting_ask_audit_ok(test, &call);
            CHECK_EQ_U64(test, posting_ask_audit_answer()->count, expected[idx]);
        }
    }
}

static void t_posting_ask_audit_note_fields_refused(ctest_t *test) {
    static const char *const note_values[] = {"7", "true", "null", "[]", "{}"};
    char args[160];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_REJECT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_write_setup(test);
    for (uint32_t tool_idx = 0u; tool_idx < 2u; tool_idx++) {
        call.tool = tool_idx == 0u ? POSTING_TOOL_REJECT : POSTING_TOOL_WITHDRAW;
        for (uint32_t idx = 0u; idx < sizeof note_values / sizeof note_values[0]; idx++) {
            (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"note\":%s}",
                           POSTING_ASK_AUDIT_WRITE_ID, note_values[idx]);
            posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        }
    }
    for (uint32_t tool_idx = 0u; tool_idx < 2u; tool_idx++) {
        call.tool = tool_idx == 0u ? POSTING_TOOL_REJECT : POSTING_TOOL_WITHDRAW;
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"extra\":1}", POSTING_ASK_AUDIT_WRITE_ID);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"post_id\":\"%s\"}",
                       POSTING_ASK_AUDIT_WRITE_ID, POSTING_ASK_AUDIT_WRITE_ID);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"reason_code\":1,\"reason_code\":2}",
                       POSTING_ASK_AUDIT_WRITE_ID);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"note\":\"a\",\"note\":\"b\"}",
                       POSTING_ASK_AUDIT_WRITE_ID);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_note_length_bounds(ctest_t *test) {
    static char note[514];
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_REJECT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = posting_ask_audit_write_long_args};
    memset(note, 'n', sizeof note);
    note[512] = '\0';
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_write_seed(test, 1u, "Draft body", hash);
    posting_ask_audit_snapshot();
    for (uint32_t tool_idx = 0u; tool_idx < 2u; tool_idx++) {
        call.tool = tool_idx == 0u ? POSTING_TOOL_REJECT : POSTING_TOOL_WITHDRAW;
        (void)snprintf(posting_ask_audit_write_long_args, sizeof posting_ask_audit_write_long_args,
                       "{\"post_id\":\"%s\",\"note\":\"%s\"}", POSTING_ASK_AUDIT_WRITE_ID, note);
        posting_ask_audit_ok(test, &call);
        note[512] = 'n';
        note[513] = '\0';
        (void)snprintf(posting_ask_audit_write_long_args, sizeof posting_ask_audit_write_long_args,
                       "{\"post_id\":\"%s\",\"note\":\"%s\"}", POSTING_ASK_AUDIT_WRITE_ID, note);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_TOO_LONG);
        note[512] = '\0';
    }
}

static void t_posting_ask_audit_schedule_args_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{}", "{\"post_id\":\"10000000000000000000000000000001\",\"at\":7}",
        "{\"at\":\"now\"}", "{\"post_id\":\"10000000000000000000000000000001\",\"at\":null}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"at\":\"now\",\"at\":\"now\"}",
        "{\"due_utc\":1}", "{\"post_id\":7,\"due_utc\":1}",
        "{\"post_id\":true,\"due_utc\":1}", "{\"post_id\":null,\"due_utc\":1}",
        "{\"post_id\":[],\"due_utc\":1}", "{\"post_id\":{},\"due_utc\":1}",
        "{\"post_id\":\"bad\",\"due_utc\":1}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":\"1\"}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":true}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":null}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":[]}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":{}}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1.5}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1e2}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":-9223372036854775809}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":9223372036854775808}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1,\"extra\":1}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"due_utc\":1,\"due_utc\":2}"
    };
    posting_ask_audit_write_setup(test);
    posting_ask_audit_args_refused(test, POSTING_TOOL_SCHEDULE, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_ask_audit_schedule_due_bounds_accepted(ctest_t *test) {
    static const char *const due_values[] = {"-9223372036854775808", "9223372036854775807"};
    char args[160];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_SCHEDULE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_write_setup(test);
    for (uint32_t idx = 0u; idx < sizeof due_values / sizeof due_values[0]; idx++) {
        (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\",\"due_utc\":%s}",
                       POSTING_ASK_AUDIT_WRITE_MISSING_ID, due_values[idx]);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
    }
}

CTEST_SUITE("posting_ask_audit_write_args",
            {"approve_args_refused", t_posting_ask_audit_approve_args_refused},
            {"approve_hex_refused", t_posting_ask_audit_approve_hex_refused},
            {"approve_keys_refused", t_posting_ask_audit_approve_keys_refused},
            {"period_args_refused", t_posting_ask_audit_period_args_refused},
            {"period_items_refused_cases", t_posting_ask_audit_period_items_refused_cases},
            {"period_count_64_and_65", t_posting_ask_audit_period_count_64_and_65},
            {"period_empty_items_accepted", t_posting_ask_audit_period_empty_items_accepted},
            {"note_post_id_refused", t_posting_ask_audit_note_post_id_refused},
            {"note_reason_refused", t_posting_ask_audit_note_reason_refused},
            {"note_reason_accepted", t_posting_ask_audit_note_reason_accepted},
            {"note_fields_refused", t_posting_ask_audit_note_fields_refused},
            {"note_length_bounds", t_posting_ask_audit_note_length_bounds},
            {"schedule_args_refused", t_posting_ask_audit_schedule_args_refused},
            {"schedule_due_bounds_accepted", t_posting_ask_audit_schedule_due_bounds_accepted})
