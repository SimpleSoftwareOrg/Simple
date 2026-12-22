#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_switch_bench;
static chan_setup_audit_snapshot chan_setup_audit_switch_before;

static void chan_setup_audit_switch_case_invalid(ctest_t *test, const char *args) {
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_switch_bench, 1u, args), EVTEST_OK);
    chan_setup_audit_expect_invalid(test, &chan_setup_audit_switch_bench, &chan_setup_audit_switch_before);
}

static void chan_setup_audit_switch_cases_invalid(ctest_t *test, const char *const *cases, size_t count) {
    size_t index;
    for (index = 0u; index < count; index++) {
        chan_setup_audit_switch_case_invalid(test, cases[index]);
    }
}

static void t_chan_setup_audit_switch_channel_missing_refused(ctest_t *test) {
    static const char *const cases[] = {"{}", "{\"enabled\":false}", "{\"enabled\":true}"};
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_enabled_missing_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1}", "{\"channel\":1,\"old_publisher_stopped\":true}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_channel_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":\"1\",\"enabled\":false}", "{\"channel\":null,\"enabled\":false}",
        "{\"channel\":true,\"enabled\":false}", "{\"channel\":[],\"enabled\":false}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_enabled_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"enabled\":\"true\"}", "{\"channel\":1,\"enabled\":1}",
        "{\"channel\":1,\"enabled\":null}", "{\"channel\":1,\"enabled\":[]}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_old_publisher_stopped_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":\"true\"}",
        "{\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":1}",
        "{\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":null}",
        "{\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":[]}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_channel_zero_and_seventeen_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":0,\"enabled\":false}", "{\"channel\":17,\"enabled\":false}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_duplicate_keys_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"channel\":2,\"enabled\":false}",
        "{\"channel\":1,\"enabled\":false,\"enabled\":true}",
        "{\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":true,\"old_publisher_stopped\":false}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_unknown_key_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"bogus\":1}", "{\"channel\":1,\"enabled\":false,\"bogus\":true}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_switch_non_object_refused(ctest_t *test) {
    static const char *const cases[] = {"", "[]", "null", "1", "{", "{} extra"};
    chan_setup_audit_open(test, &chan_setup_audit_switch_bench);
    chan_setup_audit_mark(&chan_setup_audit_switch_before);
    chan_setup_audit_switch_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

CTEST_SUITE("chan_setup_audit_switch_args",
            {"switch_channel_missing_refused", t_chan_setup_audit_switch_channel_missing_refused},
            {"switch_enabled_missing_refused", t_chan_setup_audit_switch_enabled_missing_refused},
            {"switch_channel_wrong_type_refused", t_chan_setup_audit_switch_channel_wrong_type_refused},
            {"switch_enabled_wrong_type_refused", t_chan_setup_audit_switch_enabled_wrong_type_refused},
            {"switch_old_publisher_stopped_wrong_type_refused",
             t_chan_setup_audit_switch_old_publisher_stopped_wrong_type_refused},
            {"switch_channel_zero_and_seventeen_refused",
             t_chan_setup_audit_switch_channel_zero_and_seventeen_refused},
            {"switch_duplicate_keys_refused", t_chan_setup_audit_switch_duplicate_keys_refused},
            {"switch_unknown_key_refused", t_chan_setup_audit_switch_unknown_key_refused},
            {"switch_non_object_refused", t_chan_setup_audit_switch_non_object_refused})
