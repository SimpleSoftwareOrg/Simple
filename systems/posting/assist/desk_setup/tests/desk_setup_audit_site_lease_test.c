#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

typedef struct desk_setup_audit_site_lease_case {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reason;
    uint8_t setting;
    uint8_t pad;
    const char *args;
    const char *message;
} desk_setup_audit_site_lease_case;

static desk_setup_bench desk_setup_audit_site_lease_bench;

static void desk_setup_audit_site_lease_expect(ctest_t *test, const desk_setup_audit_site_lease_case *spec) {
    assist_setup_audited audit;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_site_lease_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_site_lease_bench, spec->tool,
                                                 spec->args), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_site_lease_bench.reply_error, 1);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_site_lease_bench), 2);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_site_lease_bench, ASSIST_SETUP_AUDITED), 1);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_site_lease_bench, ASSIST_CALL_REPLY), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_site_lease_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, spec->tool);
    CHECK_EQ_U64(test, audit.caller, 1);
    CHECK_EQ_U64(test, audit.person, 1);
    CHECK_EQ_U64(test, audit.call_conn, 11);
    CHECK_EQ_U64(test, audit.setting_kind, spec->setting);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    CHECK(test, desk_setup_audit_state_same());
    CHECK_EQ_STR(test, desk_setup_audit_site_lease_bench.reply_text, spec->message);
}

static void t_desk_setup_audit_site_channel_missing(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u, .args = "{\"site_id\":42,\"flags\":1}",
        .message = "Refused: channel is required (1 to 16).\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_channel_wrong_type(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":\"1\",\"site_id\":42,\"flags\":1}",
        .message = "Refused: channel must be an integer between 1 and 16.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_channel_zero(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":0,\"site_id\":42,\"flags\":1}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_channel_seventeen(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":17,\"site_id\":42,\"flags\":1}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_id_missing(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u, .args = "{\"channel\":1,\"flags\":1}",
        .message = "Refused: site_id is required (1 to 65535).\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_id_wrong_type(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":\"42\",\"flags\":1}",
        .message = "Refused: site_id must be between 1 and 65535.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_id_zero(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":0,\"flags\":1}",
        .message = "Refused: site_id must be between 1 and 65535.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_id_65536(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":65536,\"flags\":1}",
        .message = "Refused: site_id must be between 1 and 65535.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_flags_missing(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u, .args = "{\"channel\":1,\"site_id\":42}",
        .message = "Refused: flags is required (0 to 3).\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_flags_wrong_type(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":42,\"flags\":\"1\"}",
        .message = "Refused: flags must be between 0 and 3.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_flags_four(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":42,\"flags\":4}",
        .message = "Refused: flags must be between 0 and 3.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_flags_negative(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":42,\"flags\":-1}",
        .message = "Refused: flags must be between 0 and 3.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_unknown_key(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 5u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":42,\"flags\":1,\"other\":0}",
        .message = "Refused: desk_site_set requires channel 1..16, site_id 1..65535, flags 0..3.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_duplicate_channel(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 3u, .setting = 3u,
        .args = "{\"channel\":1,\"channel\":2,\"site_id\":42,\"flags\":1}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_duplicate_site_id(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 3u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":42,\"site_id\":43,\"flags\":1}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_duplicate_flags(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 3u, .setting = 3u,
        .args = "{\"channel\":1,\"site_id\":42,\"flags\":1,\"flags\":2}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_site_invalid_json(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 5u, .outcome = 4u, .reason = 3u, .setting = 3u, .args = "{\"channel\":1",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_missing(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 5u, .setting = 4u, .args = "{}",
        .message = "Refused: lease_minutes is required (1 to 120).\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_wrong_type(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 5u, .setting = 4u, .args = "{\"lease_minutes\":\"30\"}",
        .message = "Refused: lease_minutes must be between 1 and 120.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_zero(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 5u, .setting = 4u, .args = "{\"lease_minutes\":0}",
        .message = "Refused: lease_minutes must be between 1 and 120.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_121(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 5u, .setting = 4u, .args = "{\"lease_minutes\":121}",
        .message = "Refused: lease_minutes must be between 1 and 120.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_unknown_key(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 5u, .setting = 4u,
        .args = "{\"lease_minutes\":30,\"other\":0}",
        .message = "Refused: lease_minutes must be between 1 and 120.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_duplicate(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 3u, .setting = 4u,
        .args = "{\"lease_minutes\":30,\"lease_minutes\":31}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

static void t_desk_setup_audit_lease_invalid_json(ctest_t *test) {
    static const desk_setup_audit_site_lease_case item = {
        .tool = 6u, .outcome = 4u, .reason = 3u, .setting = 4u, .args = "{\"lease_minutes\":30",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_site_lease_expect(test, &item);
}

CTEST_SUITE("desk_setup_audit_site_lease",
            {"site_channel_missing", t_desk_setup_audit_site_channel_missing},
            {"site_channel_wrong_type", t_desk_setup_audit_site_channel_wrong_type},
            {"site_channel_zero", t_desk_setup_audit_site_channel_zero},
            {"site_channel_seventeen", t_desk_setup_audit_site_channel_seventeen},
            {"site_id_missing", t_desk_setup_audit_site_id_missing},
            {"site_id_wrong_type", t_desk_setup_audit_site_id_wrong_type},
            {"site_id_zero", t_desk_setup_audit_site_id_zero},
            {"site_id_65536", t_desk_setup_audit_site_id_65536},
            {"site_flags_missing", t_desk_setup_audit_site_flags_missing},
            {"site_flags_wrong_type", t_desk_setup_audit_site_flags_wrong_type},
            {"site_flags_four", t_desk_setup_audit_site_flags_four},
            {"site_flags_negative", t_desk_setup_audit_site_flags_negative},
            {"site_unknown_key", t_desk_setup_audit_site_unknown_key},
            {"site_duplicate_channel", t_desk_setup_audit_site_duplicate_channel},
            {"site_duplicate_site_id", t_desk_setup_audit_site_duplicate_site_id},
            {"site_duplicate_flags", t_desk_setup_audit_site_duplicate_flags},
            {"site_invalid_json", t_desk_setup_audit_site_invalid_json},
            {"lease_missing", t_desk_setup_audit_lease_missing},
            {"lease_wrong_type", t_desk_setup_audit_lease_wrong_type},
            {"lease_zero", t_desk_setup_audit_lease_zero},
            {"lease_121", t_desk_setup_audit_lease_121},
            {"lease_unknown_key", t_desk_setup_audit_lease_unknown_key},
            {"lease_duplicate", t_desk_setup_audit_lease_duplicate},
            {"lease_invalid_json", t_desk_setup_audit_lease_invalid_json})
