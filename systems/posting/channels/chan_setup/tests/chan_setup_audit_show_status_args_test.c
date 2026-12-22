#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_show_bench;
static chan_setup_audit_snapshot chan_setup_audit_show_before;

static void chan_setup_audit_show_case_invalid(ctest_t *test, uint16_t tool, const char *args) {
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_show_bench, tool, args), EVTEST_OK);
    chan_setup_audit_expect_invalid(test, &chan_setup_audit_show_bench, &chan_setup_audit_show_before);
}

static void chan_setup_audit_show_cases_invalid(ctest_t *test, uint16_t tool, const char *const *cases,
                                                size_t count) {
    size_t index;
    for (index = 0u; index < count; index++) {
        chan_setup_audit_show_case_invalid(test, tool, cases[index]);
    }
}

static void t_chan_setup_audit_show_channel_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":\"1\"}", "{\"channel\":null}", "{\"channel\":true}", "{\"channel\":[]}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 0u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_show_channel_zero_and_seventeen_refused(ctest_t *test) {
    static const char *const cases[] = {"{\"channel\":0}", "{\"channel\":17}"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 0u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_show_channel_duplicated_refused(ctest_t *test) {
    static const char *const cases[] = {"{\"channel\":1,\"channel\":2}"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 0u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_show_unknown_key_refused(ctest_t *test) {
    static const char *const cases[] = {"{\"bogus\":1}", "{\"channel\":1,\"bogus\":true}"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 0u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_show_non_object_refused(ctest_t *test) {
    static const char *const cases[] = {"", "[]", "null", "\"text\"", "{", "{} extra"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 0u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_show_missing_channel_allowed(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_show_bench, 0u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_show_bench, 1u);
}

static void t_chan_setup_audit_status_channel_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":\"1\"}", "{\"channel\":null}", "{\"channel\":false}", "{\"channel\":{}}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 3u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_status_channel_zero_and_seventeen_refused(ctest_t *test) {
    static const char *const cases[] = {"{\"channel\":0}", "{\"channel\":17}"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 3u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_status_channel_duplicated_refused(ctest_t *test) {
    static const char *const cases[] = {"{\"channel\":1,\"channel\":2}"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 3u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_status_unknown_key_refused(ctest_t *test) {
    static const char *const cases[] = {"{\"bogus\":1}", "{\"channel\":1,\"extra\":1}"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 3u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_status_non_object_refused(ctest_t *test) {
    static const char *const cases[] = {"", "[]", "null", "1", "{", "{} trailing"};
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    chan_setup_audit_mark(&chan_setup_audit_show_before);
    chan_setup_audit_show_cases_invalid(test, 3u, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_status_missing_channel_allowed(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_show_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_show_bench, 3u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_show_bench, 6u);
}

CTEST_SUITE("chan_setup_audit_show_status_args",
            {"show_channel_wrong_type_refused", t_chan_setup_audit_show_channel_wrong_type_refused},
            {"show_channel_zero_and_seventeen_refused", t_chan_setup_audit_show_channel_zero_and_seventeen_refused},
            {"show_channel_duplicated_refused", t_chan_setup_audit_show_channel_duplicated_refused},
            {"show_unknown_key_refused", t_chan_setup_audit_show_unknown_key_refused},
            {"show_non_object_refused", t_chan_setup_audit_show_non_object_refused},
            {"show_missing_channel_allowed", t_chan_setup_audit_show_missing_channel_allowed},
            {"status_channel_wrong_type_refused", t_chan_setup_audit_status_channel_wrong_type_refused},
            {"status_channel_zero_and_seventeen_refused",
             t_chan_setup_audit_status_channel_zero_and_seventeen_refused},
            {"status_channel_duplicated_refused", t_chan_setup_audit_status_channel_duplicated_refused},
            {"status_unknown_key_refused", t_chan_setup_audit_status_unknown_key_refused},
            {"status_non_object_refused", t_chan_setup_audit_status_non_object_refused},
            {"status_missing_channel_allowed", t_chan_setup_audit_status_missing_channel_allowed})
