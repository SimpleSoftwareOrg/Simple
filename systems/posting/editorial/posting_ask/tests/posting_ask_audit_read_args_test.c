#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "posting_ask_audit_kit.h"

static const char *const POSTING_ASK_AUDIT_OFFSET_BAD_TYPES[] = {
    "{\"offset\":\"0\"}", "{\"offset\":true}", "{\"offset\":null}", "{\"offset\":[]}",
    "{\"offset\":{}}", "{\"offset\":1.5}", "{\"offset\":-1}", "{\"offset\":1e2}"
};

static const char *const POSTING_ASK_AUDIT_LIMIT_BAD_TYPES[] = {
    "{\"limit\":\"1\"}", "{\"limit\":true}", "{\"limit\":null}", "{\"limit\":[]}",
    "{\"limit\":{}}", "{\"limit\":1.5}", "{\"limit\":-1}", "{\"limit\":1e2}"
};

static const char *const POSTING_ASK_AUDIT_MALFORMED[] = {
    "{", "[]", "null", "1", "\"text\"", "{} trailing", "{\"offset\":0"
};

static void posting_ask_audit_read_setup(ctest_t *test) {
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    posting_ask_audit_snapshot();
}

static void posting_ask_audit_read_table(ctest_t *test, uint16_t tool, const char *const *items, uint32_t count) {
    posting_ask_audit_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = "{}"};
    for (uint32_t idx = 0u; idx < count; idx++) {
        call.args = items[idx];
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    }
}

static void t_posting_ask_audit_waiting_missing_uses_defaults(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WAITING, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 16u);
    call.args = "{\"limit\":1}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 1u);
    call.args = "{\"offset\":3}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 3u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 16u);
}

static void t_posting_ask_audit_waiting_offset_wrong_type(ctest_t *test) {
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WAITING, POSTING_ASK_AUDIT_OFFSET_BAD_TYPES,
                                 sizeof POSTING_ASK_AUDIT_OFFSET_BAD_TYPES / sizeof POSTING_ASK_AUDIT_OFFSET_BAD_TYPES[0]);
}

static void t_posting_ask_audit_waiting_limit_wrong_type(ctest_t *test) {
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WAITING, POSTING_ASK_AUDIT_LIMIT_BAD_TYPES,
                                 sizeof POSTING_ASK_AUDIT_LIMIT_BAD_TYPES / sizeof POSTING_ASK_AUDIT_LIMIT_BAD_TYPES[0]);
}

static void t_posting_ask_audit_waiting_offset_bounds(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WAITING, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_read_setup(test);
    call.args = "{\"offset\":0}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    call.args = "{\"offset\":6144}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 6144u);
    call.args = "{\"offset\":-1}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    call.args = "{\"offset\":6145}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_waiting_limit_bounds(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WAITING, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_read_setup(test);
    call.args = "{\"limit\":1}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 1u);
    call.args = "{\"limit\":16}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 16u);
    call.args = "{\"limit\":0}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    call.args = "{\"limit\":17}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_waiting_keys_duplicate_unknown(ctest_t *test) {
    static const char *const keys[] = {"{\"other\":1}", "{\"offset\":0,\"offset\":1}",
                                       "{\"limit\":1,\"limit\":2}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WAITING, keys, sizeof keys / sizeof keys[0]);
}

static void t_posting_ask_audit_alerts_missing_uses_defaults(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_ALERTS, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 16u);
    call.args = "{\"limit\":2}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 2u);
    call.args = "{\"offset\":4}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 4u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 16u);
}

static void t_posting_ask_audit_alerts_offset_wrong_type(ctest_t *test) {
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_ALERTS, POSTING_ASK_AUDIT_OFFSET_BAD_TYPES,
                                 sizeof POSTING_ASK_AUDIT_OFFSET_BAD_TYPES / sizeof POSTING_ASK_AUDIT_OFFSET_BAD_TYPES[0]);
}

static void t_posting_ask_audit_alerts_limit_wrong_type(ctest_t *test) {
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_ALERTS, POSTING_ASK_AUDIT_LIMIT_BAD_TYPES,
                                 sizeof POSTING_ASK_AUDIT_LIMIT_BAD_TYPES / sizeof POSTING_ASK_AUDIT_LIMIT_BAD_TYPES[0]);
}

static void t_posting_ask_audit_alerts_offset_bounds(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_ALERTS, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_read_setup(test);
    call.args = "{\"offset\":0}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 0u);
    call.args = "{\"offset\":6144}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 6144u);
    call.args = "{\"offset\":-1}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    call.args = "{\"offset\":6145}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_alerts_limit_bounds(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_ALERTS, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{}"};
    posting_ask_audit_read_setup(test);
    call.args = "{\"limit\":1}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 1u);
    call.args = "{\"limit\":16}";
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, 16u);
    call.args = "{\"limit\":0}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    call.args = "{\"limit\":17}";
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_alerts_keys_duplicate_unknown(ctest_t *test) {
    static const char *const keys[] = {"{\"other\":1}", "{\"offset\":0,\"offset\":1}",
                                       "{\"limit\":1,\"limit\":2}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_ALERTS, keys, sizeof keys / sizeof keys[0]);
}

static void t_posting_ask_audit_show_post_id_missing_wrong_type(ctest_t *test) {
    static const char *const wrong[] = {"{}", "{\"post_id\":7}", "{\"post_id\":true}", "{\"post_id\":null}",
                                        "{\"post_id\":[]}", "{\"post_id\":{}}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_SHOW, wrong, sizeof wrong / sizeof wrong[0]);
}

static void t_posting_ask_audit_show_post_id_hex_refused(ctest_t *test) {
    char args[128];
    char identifier[40];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_SHOW, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    identifier[31] = '\0';
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    posting_ask_audit_id_hex(0x10u, 1u, identifier);
    memcpy(identifier + 32, "0", 2u);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", "1000000000000000000000000000000A");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", "1000000000000000000000000000000g");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", "00000000000000000000000000000000");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_show_keys_duplicate_unknown(ctest_t *test) {
    static const char *const keys[] = {
        "{\"post_id\":\"10000000000000000000000000000001\",\"extra\":1}",
        "{\"post_id\":\"10000000000000000000000000000001\",\"post_id\":\"10000000000000000000000000000002\"}"
    };
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_SHOW, keys, sizeof keys / sizeof keys[0]);
}

static void t_posting_ask_audit_show_unknown_post_not_found(ctest_t *test) {
    char args[128];
    char identifier[33];
    uint8_t raw_id[EDITORIAL_ID_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_SHOW, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_id_hex(0x10u, 99u, identifier);
    posting_ask_bench_id(raw_id, 0x10u, 99u);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
    CHECK_EQ_MEM(test, posting_ask_audit_answer()->post_id, EDITORIAL_ID_BYTES, raw_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, posting_ask_audit_audit()->post_id, EDITORIAL_ID_BYTES, raw_id, EDITORIAL_ID_BYTES);
}

static void t_posting_ask_audit_where_event_id_missing_wrong_type(ctest_t *test) {
    static const char *const wrong[] = {"{}", "{\"event_id\":7}", "{\"event_id\":true}", "{\"event_id\":null}",
                                        "{\"event_id\":[]}", "{\"event_id\":{}}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WHERE, wrong, sizeof wrong / sizeof wrong[0]);
}

static void t_posting_ask_audit_where_event_id_hex_refused(ctest_t *test) {
    char args[128];
    char identifier[40];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WHERE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_id_hex(0x20u, 1u, identifier);
    identifier[31] = '\0';
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    posting_ask_audit_id_hex(0x20u, 1u, identifier);
    memcpy(identifier + 32, "0", 2u);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", "2000000000000000000000000000000A");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", "2000000000000000000000000000000g");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", "00000000000000000000000000000000");
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
}

static void t_posting_ask_audit_where_keys_duplicate_unknown(ctest_t *test) {
    static const char *const keys[] = {
        "{\"event_id\":\"20000000000000000000000000000001\",\"extra\":1}",
        "{\"event_id\":\"20000000000000000000000000000001\",\"event_id\":\"20000000000000000000000000000002\"}"
    };
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WHERE, keys, sizeof keys / sizeof keys[0]);
}

static void t_posting_ask_audit_where_unknown_event_not_found(ctest_t *test) {
    char args[128];
    char identifier[33];
    uint8_t raw_id[EDITORIAL_ID_BYTES];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_WHERE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_id_hex(0x20u, 99u, identifier);
    posting_ask_bench_id(raw_id, 0x20u, 99u);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", identifier);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_EVENT_NOT_FOUND);
    memset(raw_id, 0, sizeof raw_id);
    CHECK_EQ_MEM(test, posting_ask_audit_answer()->event_id, EDITORIAL_ID_BYTES, raw_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, posting_ask_audit_audit()->post_id, EDITORIAL_ID_BYTES, raw_id, EDITORIAL_ID_BYTES);
}

static void t_posting_ask_audit_waiting_all_unknown_duplicate(ctest_t *test) {
    static const char *const keys[] = {"{\"offset\":1}", "{\"post_id\":\"x\"}",
                                       "{\"offset\":0,\"offset\":1}"};
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WAITING_ALL, keys, sizeof keys / sizeof keys[0]);
}

static void t_posting_ask_audit_json_malformed_refused(ctest_t *test) {
    posting_ask_audit_read_setup(test);
    posting_ask_audit_read_table(test, POSTING_TOOL_WAITING, POSTING_ASK_AUDIT_MALFORMED,
                                 sizeof POSTING_ASK_AUDIT_MALFORMED / sizeof POSTING_ASK_AUDIT_MALFORMED[0]);
    posting_ask_audit_read_table(test, POSTING_TOOL_WAITING_ALL, POSTING_ASK_AUDIT_MALFORMED,
                                 sizeof POSTING_ASK_AUDIT_MALFORMED / sizeof POSTING_ASK_AUDIT_MALFORMED[0]);
}

CTEST_SUITE("posting_ask_audit_read_args",
            {"waiting_missing_uses_defaults", t_posting_ask_audit_waiting_missing_uses_defaults},
            {"waiting_offset_wrong_type", t_posting_ask_audit_waiting_offset_wrong_type},
            {"waiting_limit_wrong_type", t_posting_ask_audit_waiting_limit_wrong_type},
            {"waiting_offset_bounds", t_posting_ask_audit_waiting_offset_bounds},
            {"waiting_limit_bounds", t_posting_ask_audit_waiting_limit_bounds},
            {"waiting_keys_duplicate_unknown", t_posting_ask_audit_waiting_keys_duplicate_unknown},
            {"alerts_missing_uses_defaults", t_posting_ask_audit_alerts_missing_uses_defaults},
            {"alerts_offset_wrong_type", t_posting_ask_audit_alerts_offset_wrong_type},
            {"alerts_limit_wrong_type", t_posting_ask_audit_alerts_limit_wrong_type},
            {"alerts_offset_bounds", t_posting_ask_audit_alerts_offset_bounds},
            {"alerts_limit_bounds", t_posting_ask_audit_alerts_limit_bounds},
            {"alerts_keys_duplicate_unknown", t_posting_ask_audit_alerts_keys_duplicate_unknown},
            {"show_post_id_missing_wrong_type", t_posting_ask_audit_show_post_id_missing_wrong_type},
            {"show_post_id_hex_refused", t_posting_ask_audit_show_post_id_hex_refused},
            {"show_keys_duplicate_unknown", t_posting_ask_audit_show_keys_duplicate_unknown},
            {"show_unknown_post_not_found", t_posting_ask_audit_show_unknown_post_not_found},
            {"where_event_id_missing_wrong_type", t_posting_ask_audit_where_event_id_missing_wrong_type},
            {"where_event_id_hex_refused", t_posting_ask_audit_where_event_id_hex_refused},
            {"where_keys_duplicate_unknown", t_posting_ask_audit_where_keys_duplicate_unknown},
            {"where_unknown_event_not_found", t_posting_ask_audit_where_unknown_event_not_found},
            {"waiting_all_unknown_duplicate", t_posting_ask_audit_waiting_all_unknown_duplicate},
            {"json_malformed_refused", t_posting_ask_audit_json_malformed_refused})
