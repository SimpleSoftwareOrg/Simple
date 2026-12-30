#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"

enum { TOOLS_PERSON = 5, TOOLS_COMPOSE = 22 };

static posting_ask_access tools_book;

static void tools_give(uint8_t role, uint8_t approves) {
    const ev_head head = {.seq = 1u};
    const editorial_posting_editor_set editor = {.person = TOOLS_PERSON, .role = role};
    const editorial_posting_approver_set approver = {.person = TOOLS_PERSON, .enabled = approves};
    posting_ask_init(&tools_book);
    posting_ask_access_on_editor_set(&tools_book, &head, &editor);
    posting_ask_access_on_approver_set(&tools_book, &head, &approver);
}

static uint8_t tools_ask(uint8_t action) {
    const call_ticket ticket = {.person = TOOLS_PERSON, .caller = CALL_CALLER_PERSON, .tool = action};
    return posting_ask_authorize(&tools_book, &ticket, action);
}

static void t_a_reader_only_reads(ctest_t *test) {
    static const uint8_t reads[] = {POSTING_TOOL_WAITING, POSTING_TOOL_SHOW, POSTING_TOOL_WHERE, POSTING_TOOL_ALERTS, POSTING_TOOL_WAITING_ALL};
    static const uint8_t writes[] = {POSTING_TOOL_EDIT, POSTING_TOOL_REJECT, POSTING_TOOL_WITHDRAW, POSTING_TOOL_SCHEDULE};
    tools_give(POSTING_ROLE_READER, 0);
    for (size_t index = 0; index < sizeof reads; index++) CHECK_EQ_U64(test, tools_ask(reads[index]), POSTING_REASON_OK);
    for (size_t index = 0; index < sizeof writes; index++) CHECK_EQ_U64(test, tools_ask(writes[index]), POSTING_REASON_ROLE_DENIED);
    tools_give(POSTING_ROLE_NONE, 0);
    for (size_t index = 0; index < sizeof reads; index++) CHECK_EQ_U64(test, tools_ask(reads[index]), POSTING_REASON_ROLE_DENIED);
}

static void t_only_an_approver_approves(ctest_t *test) {
    static const uint8_t approvals[] = {POSTING_TOOL_APPROVE, POSTING_TOOL_APPROVE_PERIOD, POSTING_TOOL_CLEAR, POSTING_TOOL_RESOLVE};
    tools_give(POSTING_ROLE_EDITOR, 0);
    CHECK_EQ_U64(test, tools_ask(POSTING_TOOL_EDIT), POSTING_REASON_OK);
    for (size_t index = 0; index < sizeof approvals; index++) CHECK_EQ_U64(test, tools_ask(approvals[index]), POSTING_REASON_NOT_APPROVER);
    tools_give(POSTING_ROLE_NONE, 1u);
    for (size_t index = 0; index < sizeof approvals; index++) CHECK_EQ_U64(test, tools_ask(approvals[index]), POSTING_REASON_OK);
}

static void t_only_a_named_person_may_ask(ctest_t *test) {
    const call_ticket nobody = {.caller = CALL_CALLER_PERSON};
    const call_ticket other = {.person = TOOLS_PERSON, .caller = CALL_CALLER_PERSON + 1u};
    tools_give(POSTING_ROLE_EDITOR, 1u);
    CHECK_EQ_U64(test, posting_ask_authorize(&tools_book, &nobody, POSTING_TOOL_SHOW), POSTING_REASON_CALLER_CLASS);
    CHECK_EQ_U64(test, posting_ask_authorize(&tools_book, &other, POSTING_TOOL_SHOW), POSTING_REASON_CALLER_CLASS);
}

static void t_other_tools_are_left_to_their_own(ctest_t *test) {
    CHECK(test, posting_ask_tool_known(POSTING_TOOL_RESOLVE) && posting_ask_tool_known(POSTING_TOOL_SHOW));
    CHECK(test, !posting_ask_tool_known(TOOLS_COMPOSE) && posting_ask_answered_elsewhere(TOOLS_COMPOSE));
    CHECK(test, posting_ask_answered_elsewhere(EDITORIAL_SETUP_TOOL_FIRST) && posting_ask_answered_elsewhere(EDITORIAL_SETUP_TOOL_LAST));
    CHECK(test, !posting_ask_answered_elsewhere(POSTING_TOOL_APPROVE));
}

static void t_a_ticket_has_its_form(ctest_t *test) {
    call_request asked = {.ticket = {.caller = CALL_CALLER_PERSON}};
    CHECK(test, posting_ask_ticket_valid(&asked));
    asked.args_bytes = CALL_ARGS_MAX + 1u;
    CHECK(test, !posting_ask_ticket_valid(&asked));
    asked = (call_request){.ticket = {.caller = CALL_CALLER_LOGGED + 1u}};
    CHECK(test, !posting_ask_ticket_valid(&asked));
}

static void t_a_worker_with_every_right_may_not_ask(ctest_t *test) {
    static const uint8_t actions[] = {POSTING_TOOL_SHOW, POSTING_TOOL_EDIT, POSTING_TOOL_APPROVE};
    call_ticket worker = {.person = TOOLS_PERSON};
    tools_give(POSTING_ROLE_EDITOR, 1u);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        worker.caller = caller;
        for (size_t index = 0; index < sizeof actions; index++) {
            CHECK_EQ_U64(test, posting_ask_authorize(&tools_book, &worker, actions[index]), POSTING_REASON_CALLER_CLASS);
        }
    }
}

static void t_missing_note_for_each_role_and_action(ctest_t *test) {
    const call_ticket ticket = {.person = TOOLS_PERSON, .caller = CALL_CALLER_PERSON, .tool = POSTING_TOOL_SHOW};
    const posting_rights_ask not_owner = {.access = &tools_book, .ticket = &ticket, .is_owner = 0u};
    const posting_rights_ask is_owner = {.access = &tools_book, .ticket = &ticket, .is_owner = 1u};
    tools_give(POSTING_ROLE_NONE, 1u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "approve"), 0u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "switch_set"), 0u);
    tools_give(POSTING_ROLE_READER, 0u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "approve"), POSTING_RIGHTS_NEED_APPROVER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "approve_period"), POSTING_RIGHTS_NEED_APPROVER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "clear"), POSTING_RIGHTS_NEED_APPROVER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "resolve"), POSTING_RIGHTS_NEED_APPROVER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "switch_set"), POSTING_RIGHTS_NEED_OWNER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "route_ids_set"), POSTING_RIGHTS_NEED_OWNER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "channel_set"), POSTING_RIGHTS_NEED_OWNER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "rule_set"), POSTING_RIGHTS_NEED_OWNER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "edit"), 0u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "show"), 0u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "none"), 0u);
    tools_give(POSTING_ROLE_READER, 1u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "approve"), 0u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "resolve"), 0u);
    CHECK_EQ_U64(test, posting_rights_missing_action(&not_owner, "switch_set"), POSTING_RIGHTS_NEED_OWNER);
    CHECK_EQ_U64(test, posting_rights_missing_action(&is_owner, "switch_set"), 0u);
}

static bool tools_note_is(uint8_t missing, const char *want) {
    const core_str_t note = posting_rights_note(missing);
    return note.len == strlen(want) && memcmp(note.ptr, want, note.len) == 0;
}

static void t_the_note_names_whom_to_ask(ctest_t *test) {
    CHECK(test, tools_note_is(0u, ""));
    CHECK(test, tools_note_is(POSTING_RIGHTS_NEED_APPROVER, "You cannot approve or resolve: ask one of the approvers.\n"));
    CHECK(test, tools_note_is(POSTING_RIGHTS_NEED_OWNER, "You cannot change the channel's settings: ask one of the owners.\n"));
    CHECK(test, tools_note_is(POSTING_RIGHTS_NEED_APPROVER | POSTING_RIGHTS_NEED_OWNER,
                              "You cannot approve or resolve: ask one of the approvers.\n"
                              "You cannot change the channel's settings: ask one of the owners.\n"));
}

CTEST_SUITE("posting_rights_tools",
            {"a_reader_only_reads", t_a_reader_only_reads},
            {"only_an_approver_approves", t_only_an_approver_approves},
            {"only_a_named_person_may_ask", t_only_a_named_person_may_ask},
            {"other_tools_are_left_to_their_own", t_other_tools_are_left_to_their_own},
            {"a_ticket_has_its_form", t_a_ticket_has_its_form},
            {"a_worker_with_every_right_may_not_ask", t_a_worker_with_every_right_may_not_ask},
            {"missing_note_for_each_role_and_action", t_missing_note_for_each_role_and_action},
            {"the_note_names_whom_to_ask", t_the_note_names_whom_to_ask})
