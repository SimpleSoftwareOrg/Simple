#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

typedef struct desk_setup_audit_access_case {
   uint16_t tool;
   uint8_t setting;
   uint8_t caller;
   uint32_t person;
   uint8_t outcome;
   uint8_t reason;
   uint8_t pad[2];
   const char *message;
} desk_setup_audit_access_case;

typedef struct desk_setup_audit_access_allowed {
   uint16_t tool;
   uint8_t setting;
   uint8_t has_hash;
   const char *args;
   uint32_t outputs;
} desk_setup_audit_access_allowed;

static desk_setup_bench desk_setup_audit_access_bench;

static const desk_setup_audit_access_allowed desk_setup_audit_access_allowed_cases[5] = {
    {.tool = 3u, .setting = 1u, .has_hash = 0u, .args = "{}", .outputs = 2u},
    {.tool = 4u, .setting = 2u, .has_hash = 0u, .args = "{\"person\":2,\"enabled\":true}", .outputs = 3u},
    {.tool = 5u, .setting = 3u, .has_hash = 0u, .args = "{\"channel\":1,\"site_id\":42,\"flags\":1}",
     .outputs = 3u},
    {.tool = 6u, .setting = 4u, .has_hash = 0u, .args = "{\"lease_minutes\":30}", .outputs = 3u},
    {.tool = 7u, .setting = 5u, .has_hash = 1u,
     .args = "{\"channel\":2,\"name\":\"site_pb\",\"playbook_hash\":"
             "\"abababababababababababababababababababababababababababababababab\"}", .outputs = 3u}
};

static void desk_setup_audit_access_check_refused(ctest_t *test, const desk_setup_audit_access_case *spec) {
    assist_setup_audited audit;
    uint32_t index;
    desk_setup_bench_call call = {.tool = spec->tool, .caller = spec->caller, .person = spec->person,
                                  .args = "{}"};
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_setup_audit_access_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_access_bench.reply_error, 1);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_access_bench), 2);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_access_bench, ASSIST_SETUP_AUDITED), 1);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_access_bench, ASSIST_CALL_REPLY), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_access_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, spec->tool);
    CHECK_EQ_U64(test, audit.caller, spec->caller);
    CHECK_EQ_U64(test, audit.person, spec->person);
    CHECK_EQ_U64(test, audit.call_conn, 11);
    CHECK_EQ_U64(test, audit.setting_kind, spec->setting);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    CHECK(test, desk_setup_audit_state_same());
    CHECK_EQ_STR(test, desk_setup_audit_access_bench.reply_text, spec->message);
}

static void desk_setup_audit_access_check_allowed(ctest_t *test, const desk_setup_audit_access_allowed *spec) {
    assist_setup_audited audit;
    uint32_t index;
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_access_bench, spec->tool,
                                                 spec->args), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_access_bench.reply_error, 0);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_access_bench), spec->outputs);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_access_bench, ASSIST_SETUP_AUDITED), 1);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_access_bench, ASSIST_CALL_REPLY), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_access_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 1);
    CHECK_EQ_U64(test, audit.reason, 0);
    CHECK_EQ_U64(test, audit.action, spec->tool);
    CHECK_EQ_U64(test, audit.caller, 1);
    CHECK_EQ_U64(test, audit.person, 1);
    CHECK_EQ_U64(test, audit.call_conn, 11);
    CHECK_EQ_U64(test, audit.setting_kind, spec->setting);
    for (index = 0u; index < 32u; index++) {
        if (spec->has_hash != 0u) CHECK_EQ_U64(test, audit.value_hash[index], 0xABu);
        if (spec->has_hash == 0u) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    }
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_unseeded_owner_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 1u, .person = 1u, .outcome = 2u, .reason = 2u,
        .message = "Refused: only an active owner may use desk setup actions.\n"};
    CHECK(test, desk_setup_bench_open(&desk_setup_audit_access_bench));
    CHECK_EQ_I64(test, desk_setup_bench_add_person(&desk_setup_audit_access_bench, 1u, "Owner",
                                                   "owner@venue-example.test"), EVTEST_OK);
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_non_owner_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 1u, .person = 1u, .outcome = 2u, .reason = 2u,
        .message = "Refused: only an active owner may use desk setup actions.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "staff@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_removed_person_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 1u, .person = 1u, .outcome = 2u, .reason = 2u,
        .message = "Refused: only an active owner may use desk setup actions.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    CHECK_EQ_I64(test, desk_setup_bench_remove_person(&desk_setup_audit_access_bench, 1u, 200), EVTEST_OK);
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_desk_caller_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 2u, .person = 1u, .outcome = 2u, .reason = 1u,
        .message = "Refused: only an active owner signed in as a person may change desk settings.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_service_caller_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 3u, .person = 1u, .outcome = 2u, .reason = 1u,
        .message = "Refused: only an active owner signed in as a person may change desk settings.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_person_zero_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 1u, .person = 0u, .outcome = 2u, .reason = 1u,
        .message = "Refused: only an active owner signed in as a person may change desk settings.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_person_129_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 1u, .person = 129u, .outcome = 2u, .reason = 2u,
        .message = "Refused: only an active owner may use desk setup actions.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_unknown_person_refused(ctest_t *test) {
    static const desk_setup_audit_access_case item = {
        .tool = 3u, .setting = 1u, .caller = 1u, .person = 2u, .outcome = 2u, .reason = 2u,
        .message = "Refused: only an active owner may use desk setup actions.\n"};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_access_check_refused(test, &item);
}

static void t_desk_setup_audit_case_only_email_matches(ctest_t *test) {
    assist_setup_audited audit;
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "OWNER@VENUE-EXAMPLE.TEST", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_access_bench, 6u,
                                                 "{\"lease_minutes\":30}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_access_bench.reply_error, 0);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_access_bench), 3);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_setup_audit_access_bench, ASSIST_DESK_LEASE_MINUTES_SET), 1);
    CHECK(test, desk_setup_bench_audit(&desk_setup_audit_access_bench, &audit));
    CHECK_EQ_U64(test, audit.outcome, 1);
    CHECK_EQ_U64(test, audit.reason, 0);
    CHECK_EQ_U64(test, audit.action, 6);
    CHECK_EQ_U64(test, audit.setting_kind, 4);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_tool_index_2_passed_over(ctest_t *test) {
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_access_bench, 2u, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_access_bench), 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_tool_index_8_passed_over(ctest_t *test) {
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_call(&desk_setup_audit_access_bench, 8u, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_access_bench), 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_handled_call_writes_one_audit_and_hash_only_playbook(ctest_t *test) {
    uint32_t index;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_access_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    for (index = 0u; index < 5u; index++) {
        desk_setup_audit_access_check_allowed(test, &desk_setup_audit_access_allowed_cases[index]);
    }
}

CTEST_SUITE("desk_setup_audit_access",
            {"unseeded_owner_refused", t_desk_setup_audit_unseeded_owner_refused},
            {"non_owner_refused", t_desk_setup_audit_non_owner_refused},
            {"removed_person_refused", t_desk_setup_audit_removed_person_refused},
            {"desk_caller_refused", t_desk_setup_audit_desk_caller_refused},
            {"service_caller_refused", t_desk_setup_audit_service_caller_refused},
            {"person_zero_refused", t_desk_setup_audit_person_zero_refused},
            {"person_129_refused", t_desk_setup_audit_person_129_refused},
            {"unknown_person_refused", t_desk_setup_audit_unknown_person_refused},
            {"case_only_email_matches", t_desk_setup_audit_case_only_email_matches},
            {"tool_index_2_passed_over", t_desk_setup_audit_tool_index_2_passed_over},
            {"tool_index_8_passed_over", t_desk_setup_audit_tool_index_8_passed_over},
            {"handled_call_writes_one_audit_and_hash_only_playbook",
             t_desk_setup_audit_handled_call_writes_one_audit_and_hash_only_playbook})
