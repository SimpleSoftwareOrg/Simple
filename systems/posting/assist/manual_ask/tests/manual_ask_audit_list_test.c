#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "manual_ask_audit_helpers.h"

static manual_ask_bench manual_ask_audit_list_bench;

static void manual_ask_audit_list_refuse(ctest_t *test, const char *args,
                                         const manual_ask_audit_expect *spec) {
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_list_bench, &call, spec);
}

static void manual_ask_audit_list_allow(ctest_t *test, const char *args) {
    manual_ask_audit_expect spec = {.outputs = 2u, .outcome = ASSIST_AUDIT_ALLOWED,
                                    .reason = MANUAL_ASK_REASON_OK};
    manual_ask_bench_call call = {.tool = 8u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_allowed(test, &manual_ask_audit_list_bench, &call, &spec);
}

static const manual_ask_audit_expect manual_ask_audit_list_bad_args = {
    .reply = "invalid_argument", .outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS
};

static void t_manual_ask_audit_list_missing_offset_and_limit_accepted(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_allow(test, "{}");
    CHECK(test, strstr(manual_ask_audit_list_bench.reply_text, "\"offset\":0") != NULL);
    CHECK(test, strstr(manual_ask_audit_list_bench.reply_text, "\"total\":0") != NULL);
}

static void t_manual_ask_audit_list_unknown_key_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"other\":1}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_invalid_json_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"offset\":", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_non_object_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "[]", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_duplicate_offset_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"offset\":0,\"offset\":1}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_duplicate_limit_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"limit\":1,\"limit\":2}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_offset_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"offset\":\"0\"}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_limit_wrong_type_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"limit\":\"16\"}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_offset_zero_accepted(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_allow(test, "{\"offset\":0}");
    CHECK(test, strstr(manual_ask_audit_list_bench.reply_text, "\"offset\":0") != NULL);
}

static void t_manual_ask_audit_list_offset_6144_accepted(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_allow(test, "{\"offset\":6144}");
    CHECK(test, strstr(manual_ask_audit_list_bench.reply_text, "\"offset\":6144") != NULL);
}

static void t_manual_ask_audit_list_offset_6145_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"offset\":6145}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_offset_negative_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"offset\":-1}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_limit_1_accepted(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_allow(test, "{\"limit\":1}");
    CHECK(test, strstr(manual_ask_audit_list_bench.reply_text, "\"items\":[]") != NULL);
}

static void t_manual_ask_audit_list_limit_16_accepted(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_allow(test, "{\"limit\":16}");
}

static void t_manual_ask_audit_list_limit_0_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"limit\":0}", &manual_ask_audit_list_bad_args);
}

static void t_manual_ask_audit_list_limit_17_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_list_bench));
    manual_ask_audit_list_refuse(test, "{\"limit\":17}", &manual_ask_audit_list_bad_args);
}

CTEST_SUITE("manual_ask_audit_list",
            {"missing_offset_and_limit_accepted", t_manual_ask_audit_list_missing_offset_and_limit_accepted},
            {"unknown_key_refused", t_manual_ask_audit_list_unknown_key_refused},
            {"invalid_json_refused", t_manual_ask_audit_list_invalid_json_refused},
            {"non_object_refused", t_manual_ask_audit_list_non_object_refused},
            {"duplicate_offset_refused", t_manual_ask_audit_list_duplicate_offset_refused},
            {"duplicate_limit_refused", t_manual_ask_audit_list_duplicate_limit_refused},
            {"offset_wrong_type_refused", t_manual_ask_audit_list_offset_wrong_type_refused},
            {"limit_wrong_type_refused", t_manual_ask_audit_list_limit_wrong_type_refused},
            {"offset_zero_accepted", t_manual_ask_audit_list_offset_zero_accepted},
            {"offset_6144_accepted", t_manual_ask_audit_list_offset_6144_accepted},
            {"offset_6145_refused", t_manual_ask_audit_list_offset_6145_refused},
            {"offset_negative_refused", t_manual_ask_audit_list_offset_negative_refused},
            {"limit_1_accepted", t_manual_ask_audit_list_limit_1_accepted},
            {"limit_16_accepted", t_manual_ask_audit_list_limit_16_accepted},
            {"limit_0_refused", t_manual_ask_audit_list_limit_0_refused},
            {"limit_17_refused", t_manual_ask_audit_list_limit_17_refused})
