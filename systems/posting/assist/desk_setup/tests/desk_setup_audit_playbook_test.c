#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

typedef struct desk_setup_audit_playbook_case {
    uint8_t outcome;
    uint8_t reason;
    uint8_t pad[2];
    const char *args;
    const char *message;
} desk_setup_audit_playbook_case;

static desk_setup_bench desk_setup_audit_playbook_bench;

static const char desk_setup_audit_playbook_args_name_32[] =
    "{\"channel\":7,\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\",\"playbook_hash\""
    ":\"abababababababababababababababababababababababababababababababab\"}";

static void desk_setup_audit_playbook_expect(ctest_t *test,
                                          const desk_setup_audit_playbook_case *spec) {
    assist_setup_audited audit;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_playbook_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_playbook_bench, 7u,
                                                 spec->args), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_playbook_bench.reply_error, 1);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_playbook_bench), 2);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_playbook_bench, ASSIST_SETUP_AUDITED), 1);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_playbook_bench, ASSIST_CALL_REPLY), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_playbook_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, 7);
    CHECK_EQ_U64(test, audit.caller, 1);
    CHECK_EQ_U64(test, audit.person, 1);
    CHECK_EQ_U64(test, audit.call_conn, 11);
    CHECK_EQ_U64(test, audit.setting_kind, 5);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    CHECK(test, desk_setup_audit_state_same());
    CHECK_EQ_STR(test, desk_setup_audit_playbook_bench.reply_text, spec->message);
}

static void t_desk_setup_audit_playbook_name_33_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\""
            ",\"playbook_hash\":\"ababababababababababababababababababa"
            "bababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_32_allowed(ctest_t *test) {
    assist_setup_audited audit;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_playbook_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_playbook_bench, 7u,
                                                 desk_setup_audit_playbook_args_name_32), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_playbook_bench.reply_error, 0);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_playbook_bench), 3);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_playbook_bench, ASSIST_PLAYBOOK_SET), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_playbook_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 1);
    CHECK_EQ_U64(test, audit.reason, 0);
    CHECK_EQ_U64(test, audit.action, 7);
    CHECK_EQ_U64(test, audit.setting_kind, 5);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0xABu);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_playbook_name_starts_digit_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"1abc\",\"playbook_hash\":\"abababababa"
            "babababababababababababababababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_uppercase_first_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"Abc\",\"playbook_hash\":\"abababababab"
            "abababababababababababababababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_uppercase_later_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"abcD\",\"playbook_hash\":\"abababababa"
            "babababababababababababababababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_hyphen_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"a-b\",\"playbook_hash\":\"abababababab"
            "abababababababababababababababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_leading_underscore_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"_abc\",\"playbook_hash\":\"abababababa"
            "babababababababababababababababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_empty_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"\",\"playbook_hash\":\"abababababababa"
            "babababababababababababababababababababababababab\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_63_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"aaaaaaaa"
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
            "\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_65_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"aaaaaaaa"
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
            "aa\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_uppercase_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"AAAAAAAA"
            "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
            "A\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_non_hex_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"gggggggg"
            "ggggggggggggggggggggggggggggggggggggggggggggggggggggggg"
            "g\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_all_zero_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"00000000"
            "0000000000000000000000000000000000000000000000000000000"
            "0\"}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_channel_missing_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"name\":\"site_pb\",\"playbook_hash\":\"abababababababababab"
            "abababababababababababababababababababababab\"}",
        .message = "Refused: channel is required (1 to 16).\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_channel_wrong_type_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":\"7\",\"name\":\"site_pb\",\"playbook_hash\":\"ababab"
            "abababababababababababababababababababababababababababa"
            "bab\"}",
        .message = "Refused: channel must be an integer between 1 and 16.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_channel_zero_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":0,\"name\":\"site_pb\",\"playbook_hash\":\"abababab"
            "abababababababababababababababababababababababababababa"
            "b\"}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_channel_seventeen_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":17,\"name\":\"site_pb\",\"playbook_hash\":\"abababa"
            "bababababababababababababababababababababababababababab"
            "ab\"}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_missing_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"playbook_hash\":\"ababababababababababababa"
            "bababababababababababababababababababab\"}",
        .message = "Refused: playbook name is required (1 to 32 bytes, [a-z][a-z0-9_]*).\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_name_wrong_type_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":5,\"playbook_hash\":\"abababababababab"
            "abababababababababababababababababababababababab\"}",
        .message = "Refused: playbook name must be a string ([a-z][a-z0-9_]*, 1..32 bytes).\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_missing_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\"}",
        .message = "Refused: playbook_hash is required (64 lowercase hex chars).\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_hash_wrong_type_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":5}",
        .message = "Refused: playbook_hash must be 64 lowercase hex chars.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_unknown_key_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"abababab"
            "abababababababababababababababababababababababababababa"
            "b\",\"other\":0}",
        .message = "Refused: playbook_set needs channel 1..16, [a-z][a-z0-9_]* name, non-zero 64-hex hash.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_duplicate_channel_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"channel\":8,\"name\":\"site_pb\",\"playbook_has"
            "h\":\"abababababababababababababababababababababababababa"
            "babababababab\"}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_duplicate_name_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"name\":\"site_pc\",\"playboo"
            "k_hash\":\"ababababababababababababababababababababababab"
            "ababababababababab\"}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_duplicate_hash_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"abababab"
            "abababababababababababababababababababababababababababa"
            "b\",\"playbook_hash\":\"abababababababababababababababababa"
            "babababababababababababababab\"}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_invalid_json_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "{\"channel\":7,\"name\":\"site_pb\"",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

static void t_desk_setup_audit_playbook_non_object_refused(ctest_t *test) {
    static const desk_setup_audit_playbook_case item = {
        .outcome = 4u, .reason = 3u,
        .args = "null",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_playbook_expect(test, &item);
}

CTEST_SUITE("desk_setup_audit_playbook",
            {"name_33_refused", t_desk_setup_audit_playbook_name_33_refused},
            {"name_32_allowed", t_desk_setup_audit_playbook_name_32_allowed},
            {"name_starts_digit_refused", t_desk_setup_audit_playbook_name_starts_digit_refused},
            {"name_uppercase_first_refused", t_desk_setup_audit_playbook_name_uppercase_first_refused},
            {"name_uppercase_later_refused", t_desk_setup_audit_playbook_name_uppercase_later_refused},
            {"name_hyphen_refused", t_desk_setup_audit_playbook_name_hyphen_refused},
            {"name_leading_underscore_refused", t_desk_setup_audit_playbook_name_leading_underscore_refused},
            {"name_empty_refused", t_desk_setup_audit_playbook_name_empty_refused},
            {"hash_63_refused", t_desk_setup_audit_playbook_hash_63_refused},
            {"hash_65_refused", t_desk_setup_audit_playbook_hash_65_refused},
            {"hash_uppercase_refused", t_desk_setup_audit_playbook_hash_uppercase_refused},
            {"hash_non_hex_refused", t_desk_setup_audit_playbook_hash_non_hex_refused},
            {"hash_all_zero_refused", t_desk_setup_audit_playbook_hash_all_zero_refused},
            {"channel_missing_refused", t_desk_setup_audit_playbook_channel_missing_refused},
            {"channel_wrong_type_refused", t_desk_setup_audit_playbook_channel_wrong_type_refused},
            {"channel_zero_refused", t_desk_setup_audit_playbook_channel_zero_refused},
            {"channel_seventeen_refused", t_desk_setup_audit_playbook_channel_seventeen_refused},
            {"name_missing_refused", t_desk_setup_audit_playbook_name_missing_refused},
            {"name_wrong_type_refused", t_desk_setup_audit_playbook_name_wrong_type_refused},
            {"hash_missing_refused", t_desk_setup_audit_playbook_hash_missing_refused},
            {"hash_wrong_type_refused", t_desk_setup_audit_playbook_hash_wrong_type_refused},
            {"unknown_key_refused", t_desk_setup_audit_playbook_unknown_key_refused},
            {"duplicate_channel_refused", t_desk_setup_audit_playbook_duplicate_channel_refused},
            {"duplicate_name_refused", t_desk_setup_audit_playbook_duplicate_name_refused},
            {"duplicate_hash_refused", t_desk_setup_audit_playbook_duplicate_hash_refused},
            {"invalid_json_refused", t_desk_setup_audit_playbook_invalid_json_refused},
            {"non_object_refused", t_desk_setup_audit_playbook_non_object_refused})
