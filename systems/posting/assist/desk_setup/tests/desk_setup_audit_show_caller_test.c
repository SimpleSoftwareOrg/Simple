#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

typedef struct desk_setup_audit_show_caller_case {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reason;
    uint8_t setting;
    uint8_t pad;
    const char *args;
    const char *message;
} desk_setup_audit_show_caller_case;

static desk_setup_bench desk_setup_audit_show_caller_bench;

static void desk_setup_audit_show_caller_expect(ctest_t *test,
                                                const desk_setup_audit_show_caller_case *spec) {
    assist_setup_audited audit;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_show_caller_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_show_caller_bench, spec->tool,
                                                 spec->args), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_show_caller_bench.reply_error, 1);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_show_caller_bench), 2);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_show_caller_bench, ASSIST_SETUP_AUDITED), 1);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_show_caller_bench, ASSIST_CALL_REPLY), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_show_caller_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, spec->tool);
    CHECK_EQ_U64(test, audit.caller, 1);
    CHECK_EQ_U64(test, audit.person, 1);
    CHECK_EQ_U64(test, audit.call_conn, 11);
    CHECK_EQ_U64(test, audit.setting_kind, spec->setting);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    CHECK(test, desk_setup_audit_state_same());
    CHECK_EQ_STR(test, desk_setup_audit_show_caller_bench.reply_text, spec->message);
}

static void t_desk_setup_audit_show_channel_wrong_type(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "{\"channel\":\"1\"}",
        .message = "Refused: channel must be an integer between 1 and 16.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_show_channel_zero(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "{\"channel\":0}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_show_channel_seventeen(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "{\"channel\":17}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_show_unknown_key(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "{\"other\":1}",
        .message = "Refused: channel must be between 1 and 16.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_show_duplicate_channel(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "{\"channel\":1,\"channel\":2}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_show_invalid_json(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "{\"channel\":",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_show_non_object(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 3u, .outcome = 4u, .reason = 3u, .setting = 1u, .args = "[]",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_person_missing(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u, .args = "{\"enabled\":true}",
        .message = "Refused: person is required (1 to 4294967295).\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_person_wrong_type(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u,
        .args = "{\"person\":\"1\",\"enabled\":true}",
        .message = "Refused: person must be an integer between 1 and 4294967295.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_person_zero(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u, .args = "{\"person\":0,\"enabled\":true}",
        .message = "Refused: person must be between 1 and 4294967295.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_person_over_u32(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u,
        .args = "{\"person\":4294967296,\"enabled\":true}",
        .message = "Refused: person must be between 1 and 4294967295.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_enabled_missing(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u, .args = "{\"person\":2}",
        .message = "Refused: enabled boolean is required.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_enabled_wrong_type(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u,
        .args = "{\"person\":2,\"enabled\":1}",
        .message = "Refused: enabled must be true or false.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_unknown_key(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u,
        .args = "{\"person\":2,\"enabled\":true,\"other\":1}",
        .message = "Refused: desk_caller_set requires person >= 1 and enabled boolean.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_duplicate_person(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u,
        .args = "{\"person\":2,\"person\":3,\"enabled\":true}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_duplicate_enabled(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u,
        .args = "{\"person\":2,\"enabled\":true,\"enabled\":false}",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_invalid_json(ctest_t *test) {
    static const desk_setup_audit_show_caller_case item = {
        .tool = 4u, .outcome = 4u, .reason = 3u, .setting = 2u, .args = "{\"person\":2",
        .message = "Refused: arguments are not a valid JSON object.\n"};
    desk_setup_audit_show_caller_expect(test, &item);
}

static void t_desk_setup_audit_caller_full_seventeenth(ctest_t *test) {
    assist_setup_audited audit;
    desk_ask_state *ask;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_show_caller_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    ask = desk_setup_bench_ask_state();
    for (index = 1u; index <= 16u; index++) {
        assist_desk_caller_set item = {.person = index, .enabled = 1u};
        ev_head head = {.kind = ASSIST_DESK_CALLER_SET, .len = sizeof item, .seq = index};
        CHECK(test, desk_ask_fold(ask, &head, &item));
    }
    CHECK_EQ_U64(test, desk_ask_caller_count(ask), 16);
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_show_caller_bench, 4u,
        "{\"person\":17,\"enabled\":true}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_show_caller_bench.reply_error, 1);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_show_caller_bench), 2);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_show_caller_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 2);
    CHECK_EQ_U64(test, audit.reason, 6);
    CHECK_EQ_U64(test, audit.action, 4);
    CHECK_EQ_U64(test, audit.setting_kind, 2);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_show_caller_bench, ASSIST_DESK_CALLER_SET), 0);
    CHECK_EQ_STR(test, desk_setup_audit_show_caller_bench.reply_text,
                 "Refused: desk callers list is full (max 16).\n");
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_show_missing_channel_shows_all(ctest_t *test) {
    assist_setup_audited audit;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_show_caller_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_show_caller_bench, 3u, "{}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_show_caller_bench.reply_error, 0);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_show_caller_bench), 2);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_show_caller_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 1);
    CHECK_EQ_U64(test, audit.reason, 0);
    CHECK_EQ_U64(test, audit.setting_kind, 1);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_caller_sixteenth_allowed(ctest_t *test) {
    assist_setup_audited audit;
    desk_ask_state *ask;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_show_caller_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    ask = desk_setup_bench_ask_state();
    for (index = 1u; index <= 15u; index++) {
        assist_desk_caller_set item = {.person = index, .enabled = 1u};
        ev_head head = {.kind = ASSIST_DESK_CALLER_SET, .len = sizeof item, .seq = index};
        CHECK(test, desk_ask_fold(ask, &head, &item));
    }
    CHECK_EQ_U64(test, desk_ask_caller_count(ask), 15);
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_show_caller_bench, 4u,
                                                 "{\"person\":16,\"enabled\":true}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_show_caller_bench.reply_error, 0);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_show_caller_bench), 3);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_show_caller_bench, ASSIST_DESK_CALLER_SET), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_show_caller_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 1);
    CHECK_EQ_U64(test, audit.reason, 0);
    CHECK_EQ_U64(test, audit.setting_kind, 2);
    CHECK(test, desk_setup_audit_state_same());
}

static void desk_setup_audit_show_fill(void) {
    desk_ask_state *ask = desk_setup_bench_ask_state();
    desk_jobs_state *jobs = desk_setup_bench_jobs();
    for (uint32_t slot = 0u; slot < DESK_ASK_CALLERS_CAP; slot++) {
        ask->callers[slot] = (desk_ask_caller){.person = UINT32_MAX - slot, .enabled = 1u, .used = 1u};
    }
    for (uint32_t slot = 0u; slot < ASSIST_CHANNELS_MAX; slot++) {
        ask->sites[slot] = (desk_ask_site){.site_id = UINT16_MAX, .flags = UINT8_MAX, .present = 1u};
        jobs->playbooks[slot].present = 1u;
        jobs->playbooks[slot].name_bytes = ASSIST_PLAYBOOK_NAME_MAX;
        memset(jobs->playbooks[slot].playbook_name, 'p', ASSIST_PLAYBOOK_NAME_MAX);
        memset(jobs->playbooks[slot].playbook_hash, 0xAB, ASSIST_HASH_BYTES);
    }
}

static void t_desk_setup_audit_show_with_everything_set_is_whole(ctest_t *test) {
    static const char last[] = "  ch=16 site=65535 flags=255 playbook=pppppppppppppppppppppppppppppppp hash=abababababababab\n";
    const char *text = desk_setup_audit_show_caller_bench.reply_text;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_show_caller_bench, "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_show_fill();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_show_caller_bench, 3u, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_show_caller_bench.reply_error, 0);
    CHECK(test, strstr(text, "  caller=4294967280\n") != NULL);
    CHECK(test, strlen(text) > sizeof last && strcmp(text + strlen(text) + 1u - sizeof last, last) == 0);
}

CTEST_SUITE("desk_setup_audit_show_caller",
            {"show_channel_wrong_type", t_desk_setup_audit_show_channel_wrong_type},
            {"show_channel_zero", t_desk_setup_audit_show_channel_zero},
            {"show_channel_seventeen", t_desk_setup_audit_show_channel_seventeen},
            {"show_unknown_key", t_desk_setup_audit_show_unknown_key},
            {"show_duplicate_channel", t_desk_setup_audit_show_duplicate_channel},
            {"show_invalid_json", t_desk_setup_audit_show_invalid_json},
            {"show_non_object", t_desk_setup_audit_show_non_object},
            {"caller_person_missing", t_desk_setup_audit_caller_person_missing},
            {"caller_person_wrong_type", t_desk_setup_audit_caller_person_wrong_type},
            {"caller_person_zero", t_desk_setup_audit_caller_person_zero},
            {"caller_person_over_u32", t_desk_setup_audit_caller_person_over_u32},
            {"caller_enabled_missing", t_desk_setup_audit_caller_enabled_missing},
            {"caller_enabled_wrong_type", t_desk_setup_audit_caller_enabled_wrong_type},
            {"caller_unknown_key", t_desk_setup_audit_caller_unknown_key},
            {"caller_duplicate_person", t_desk_setup_audit_caller_duplicate_person},
            {"caller_duplicate_enabled", t_desk_setup_audit_caller_duplicate_enabled},
            {"caller_invalid_json", t_desk_setup_audit_caller_invalid_json},
            {"caller_sixteenth_allowed", t_desk_setup_audit_caller_sixteenth_allowed},
            {"caller_full_seventeenth", t_desk_setup_audit_caller_full_seventeenth},
            {"show_missing_channel_shows_all", t_desk_setup_audit_show_missing_channel_shows_all},
            {"show_with_everything_set_is_whole", t_desk_setup_audit_show_with_everything_set_is_whole})
