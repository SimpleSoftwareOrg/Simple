#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

static chan_setup_bench chan_setup_audit_watch_args_bench;
static chan_setup_audit_snapshot chan_setup_audit_watch_args_before;

static void chan_setup_audit_watch_args_case_invalid(ctest_t *test, const char *args) {
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_watch_args_bench, 2u, args), EVTEST_OK);
    chan_setup_audit_expect_invalid(test, &chan_setup_audit_watch_args_bench,
                                    &chan_setup_audit_watch_args_before);
}

static void chan_setup_audit_watch_args_cases_invalid(ctest_t *test, const char *const *cases, size_t count) {
    size_t index;
    for (index = 0u; index < count; index++) {
        chan_setup_audit_watch_args_case_invalid(test, cases[index]);
    }
}

static void t_chan_setup_audit_watch_policy_fields_missing_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{}",
        "{\"repeat_s\":300,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_until_fields_missing_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}",
        "{\"channel\":1,\"until_utc\":1}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\"}",
        "{\"channel\":1}",
        "{\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\"}",
        "{\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_policy_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"first_delay_s\":\"60\",\"repeat_s\":300,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":null,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":true}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_until_wrong_type_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":\"1\",\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}",
        "{\"channel\":1,\"pub_id\":17,\"until_utc\":1}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":\"1\"}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_policy_bounds_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"first_delay_s\":59,\"repeat_s\":300,\"watch_days\":1}",
        "{\"first_delay_s\":86401,\"repeat_s\":300,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":299,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":604801,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":0}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":91}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_until_channel_zero_and_seventeen_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":0,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}",
        "{\"channel\":17,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_until_utc_zero_and_negative_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":0}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":-1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_pub_id_31_and_33_chars_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f1\",\"until_utc\":1}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f100\",\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_pub_id_upper_case_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"pub_id\":\"0102030405060708090A0B0C0D0E0F10\",\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_pub_id_non_hex_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f1g\",\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_pub_id_all_zero_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"pub_id\":\"00000000000000000000000000000000\",\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_policy_duplicate_keys_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"first_delay_s\":60,\"first_delay_s\":61,\"repeat_s\":300,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"repeat_s\":301,\"watch_days\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"watch_days\":2}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_until_duplicate_keys_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"channel\":2,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1,\"until_utc\":2}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_unknown_key_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"bogus\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"bogus\":true}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1,\"bogus\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_non_object_refused(ctest_t *test) {
    static const char *const cases[] = {"", "[]", "null", "\"text\"", "{", "{} trailing"};
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_policy_with_partial_until_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"channel\":1}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\"}",
        "{\"first_delay_s\":60,\"repeat_s\":300,\"watch_days\":1,\"until_utc\":1}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_chan_setup_audit_watch_until_with_partial_policy_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1,\"first_delay_s\":60}",
        "{\"channel\":1,\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1,\"first_delay_s\":60,\"repeat_s\":300}"
    };
    chan_setup_audit_open(test, &chan_setup_audit_watch_args_bench);
    chan_setup_audit_mark(&chan_setup_audit_watch_args_before);
    chan_setup_audit_watch_args_cases_invalid(test, cases, sizeof cases / sizeof cases[0]);
}

CTEST_SUITE("chan_setup_audit_watch_args",
            {"watch_policy_fields_missing_refused", t_chan_setup_audit_watch_policy_fields_missing_refused},
            {"watch_until_fields_missing_refused", t_chan_setup_audit_watch_until_fields_missing_refused},
            {"watch_policy_wrong_type_refused", t_chan_setup_audit_watch_policy_wrong_type_refused},
            {"watch_until_wrong_type_refused", t_chan_setup_audit_watch_until_wrong_type_refused},
            {"watch_policy_bounds_refused", t_chan_setup_audit_watch_policy_bounds_refused},
            {"watch_until_channel_zero_and_seventeen_refused",
             t_chan_setup_audit_watch_until_channel_zero_and_seventeen_refused},
            {"watch_until_utc_zero_and_negative_refused",
             t_chan_setup_audit_watch_until_utc_zero_and_negative_refused},
            {"watch_pub_id_31_and_33_chars_refused",
             t_chan_setup_audit_watch_pub_id_31_and_33_chars_refused},
            {"watch_pub_id_upper_case_refused", t_chan_setup_audit_watch_pub_id_upper_case_refused},
            {"watch_pub_id_non_hex_refused", t_chan_setup_audit_watch_pub_id_non_hex_refused},
            {"watch_pub_id_all_zero_refused", t_chan_setup_audit_watch_pub_id_all_zero_refused},
            {"watch_policy_duplicate_keys_refused", t_chan_setup_audit_watch_policy_duplicate_keys_refused},
            {"watch_until_duplicate_keys_refused", t_chan_setup_audit_watch_until_duplicate_keys_refused},
            {"watch_unknown_key_refused", t_chan_setup_audit_watch_unknown_key_refused},
            {"watch_non_object_refused", t_chan_setup_audit_watch_non_object_refused},
            {"watch_policy_with_partial_until_refused",
             t_chan_setup_audit_watch_policy_with_partial_until_refused},
            {"watch_until_with_partial_policy_refused",
             t_chan_setup_audit_watch_until_with_partial_policy_refused})
