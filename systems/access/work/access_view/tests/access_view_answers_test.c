#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

typedef struct access_view_answer_case {
    uint8_t outcome;
    uint16_t tool;
    uint8_t refusal;
    const char *tail;
    const char *text;
    bool is_error;
} access_view_answer_case;

static const access_view_answer_case g_refusal_cases[] = {
    {ACCESS_REFUSED, 0, 0, "", "Refused: this is not possible.\n", true},
    {ACCESS_REFUSED, 0, 1, "", "Refused: you are not known here.\n", true},
    {ACCESS_REFUSED, 0, 2, "", "Refused: only an owner may do this.\n", true},
    {ACCESS_REFUSED, 0, 3, "", "Refused: only a person may do this, not a program.\n", true},
    {ACCESS_REFUSED, 0, 4, "", "Refused: there is no such number.\n", true},
    {ACCESS_REFUSED, 0, 5, "", "Refused: the last owner who can sign in stays.\n", true},
    {ACCESS_REFUSED, 0, 6, "", "Refused: this person is an owner already.\n", true},
    {ACCESS_REFUSED, 0, 7, "", "Refused: the address of this person is not on the list of owners.\n", true},
    {ACCESS_REFUSED, 0, 8, "", "Refused: this person is in this team already.\n", true},
    {ACCESS_REFUSED, 0, 9, "", "Refused: this person is not in this team.\n", true},
    {ACCESS_REFUSED, 0, 10, "", "Refused: there is no room in this team.\n", true},
    {ACCESS_REFUSED, 0, 11, "", "Refused: the last passkey stays; add another one first.\n", true},
    {ACCESS_REFUSED, 0, 12, "", "Refused: an owner keeps two passkeys; add another one first.\n", true},
    {ACCESS_REFUSED, 0, 13, "", "Refused: this act has its yes already.\n", true},
    {ACCESS_REFUSED, 0, 14, "", "Refused: this machine is in already.\n", true},
    {ACCESS_REFUSED, 0, 15, "", "Refused: the paper can only be replaced.\n", true},
    {ACCESS_REFUSED, 0, 16, "", "Refused: this opener is not the paper.\n", true},
    {ACCESS_REFUSED, 0, 17, "", "Refused: too many questions wait; answer one first.\n", true},
    {ACCESS_REFUSED, 0, 18, "", "Refused: there is no room for another opener.\n", true},
    {ACCESS_REFUSED, 0, 19, "", "Refused: this is not possible.\n", true},
    {ACCESS_REFUSED, 0, 20, "", "Refused: the time is not known yet.\n", true},
    {ACCESS_REFUSED, 0, 21, "", "Refused: this is not possible.\n", true},
};

static const access_view_answer_case g_other_cases[] = {
    {ACCESS_OPEN_ALREADY, 7, 0, "", "The same question is open already: open /door/act/500 and touch a passkey.\n", false},
    {ACCESS_PAGE, 3, 0, "", "Make the invitation on the page /door/invite. The page shows the link once.\n", false},
    {ACCESS_DONE, 4, 0, "", "Invitation 5 is withdrawn.\n", false},
    {ACCESS_DONE, 5, 0, "", "Person 5 is removed.\n", false},
    {ACCESS_DONE, 8, 0, "", "Person 5 is out of the team of project 80.\n", false},
    {ACCESS_DONE, 10, 0, "", "Passkey 5 is removed.\n", false},
    {ACCESS_DONE, 12, 0, "", "Session 5 is ended.\n", false},
    {ACCESS_DONE, 14, 0, "", "Act 500 is refused. It opens nothing.\n", false},
    {ACCESS_DONE, 0, 0, "", "Refused: this could not be read or done.\n", true},
    {ACCESS_BAD_ARGUMENTS, 0, 0, "bad input", "bad input", true},
    {ACCESS_BROKEN, 0, 0, "", "Refused: this could not be read or done.\n", true},
    {ACCESS_PAGE, ACCESS_TOOL_COUNT, 0, "", "Refused: this could not be read or done.\n", true},
    {ACCESS_LIST, 3, 0, "", "Refused: this could not be read or done.\n", true},
    {0, 0, 0, "", "Refused: this could not be read or done.\n", true},
    {9, 0, 0, "", "Refused: this could not be read or done.\n", true},
};

static bool check_case(const access_view_answer_case *row) {
    uint32_t length = (uint32_t)strlen(row->tail);
    access_answered answered = {.call = {.ticket = {.conn = 77, .person = 1, .tool = row->tool, .caller = CALL_CALLER_PERSON}},
                                .number = 500, .first = 5, .second = 80, .text_bytes = (uint16_t)length,
                                .outcome = row->outcome, .refusal = row->refusal};
    access_view_bench_call(&answered, row->tail, length);
    return access_view_bench_text_is(row->text, row->is_error, 77);
}

static void t_every_answer_has_its_text(ctest_t *test) {
    access_view_bench_load_fixture();
    for (uint32_t index = 0; index < sizeof g_other_cases / sizeof g_other_cases[0]; index++) {
        CHECK(test, check_case(&g_other_cases[index]));
    }
    for (uint32_t index = 0; index < sizeof g_refusal_cases / sizeof g_refusal_cases[0]; index++) {
        CHECK(test, check_case(&g_refusal_cases[index]));
    }
}

static void t_a_touch_is_answered_by_its_act(ctest_t *test) {
    access_answered waits = {.call = {.ticket = {.conn = 77, .person = 1, .tool = ACCESS_TOOL_TEAM_ADD, .caller = CALL_CALLER_PERSON}},
                             .outcome = ACCESS_WAITS};
    acts_asked asked = {.asking_part = ACTS_PART_PEOPLE};
    access_view_bench_load_fixture();
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, 30, 20, &waits);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 31, 20, &asked);
    CHECK(test, access_view_bench_text_is(
        "This waits for a touch: open /door/act/31 and touch a passkey. Nothing happens before that.\n", false, 77));
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 32, 20, &asked);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
}

static void t_an_opener_is_answered_through_the_keyring(ctest_t *test) {
    access_answered waits = {.call = {.ticket = {.conn = 77, .person = 1, .tool = ACCESS_TOOL_MACHINE_IN, .caller = CALL_CALLER_PERSON}},
                             .outcome = ACCESS_WAITS};
    keyring_opener_asked opener = {0};
    acts_asked asked = {.asking_part = ACTS_PART_KEYS};
    access_view_bench_load_fixture();
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, 30, 20, &waits);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_OPENER_ASKED, 31, 20, &opener);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 32, 31, &asked);
    CHECK(test, access_view_bench_text_is(
        "This waits for a touch: open /door/act/32 and touch a passkey. Nothing happens before that.\n", false, 77));
}

static void t_the_act_of_somebody_else_answers_nobody(ctest_t *test) {
    access_answered waits = {.call = {.ticket = {.conn = 77, .person = 1, .tool = ACCESS_TOOL_TEAM_ADD, .caller = CALL_CALLER_PERSON}},
                             .outcome = ACCESS_WAITS};
    acts_asked people = {.asking_part = ACTS_PART_PEOPLE};
    static const uint8_t bad_parts[3] = {ACTS_PART_MONEY, ACTS_PART_APPLICATION, ACTS_PART_QUESTIONS};
    access_view_bench_load_fixture();
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, 30, 20, &waits);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 31, 19, &people);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 31, 0, &people);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
    for (uint32_t index = 0; index < 3u; index++) {
        acts_asked wrong = {.asking_part = bad_parts[index]};
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 31, 20, &wrong);
        CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
    }
    access_view_bench_reset();
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 31, 0, &people);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
}

static void t_another_answer_ends_the_waiting(ctest_t *test) {
    access_answered waits = {.call = {.ticket = {.conn = 77, .person = 1, .tool = ACCESS_TOOL_TEAM_ADD, .caller = CALL_CALLER_PERSON}},
                             .outcome = ACCESS_WAITS};
    access_answered done = {.call = {.ticket = {.conn = 88, .person = 1, .tool = ACCESS_TOOL_SESSION_END, .caller = CALL_CALLER_PERSON}},
                            .first = 5, .outcome = ACCESS_DONE};
    acts_asked asked = {.asking_part = ACTS_PART_PEOPLE};
    access_view_bench_load_fixture();
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, 30, 20, &waits);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, 31, 21, &done);
    CHECK(test, access_view_bench_text_is("Session 5 is ended.\n", false, 88));
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 32, 20, &asked);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
}

static void t_content_is_named_by_its_number(ctest_t *test) {
    access_answered waits = {.call = {.ticket = {.conn = 77, .person = 1, .tool = ACCESS_TOOL_CONTENT_OPEN, .caller = CALL_CALLER_PERSON}},
                             .outcome = ACCESS_WAITS};
    looks_asked asked = {0};
    static const char *const expected[3] = {
        "The content of event 7 in system 3 is open. The look is noted as number 32.\n",
        "Only the shape of event 7 in system 3 may be seen. The look is noted as number 32.\n",
        "Refused: the content of event 7 in system 3 stays closed. The try is noted as number 32.\n",
    };
    for (uint32_t answer = 1; answer <= 3u; answer++) {
        looks_noted wrong = {.asked = 30, .event = 7, .system = 3, .answer = (uint8_t)answer};
        looks_noted zero = {.asked = 0, .event = 7, .system = 3, .answer = (uint8_t)answer};
        looks_noted right = {.asked = 31, .event = 7, .system = 3, .answer = (uint8_t)answer};
        access_view_bench_load_fixture();
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED, 29, 0, &zero);
        CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ANSWERED, 30, 20, &waits);
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED, 30, 20, &zero);
        CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_ASKED, 31, 20, &asked);
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED, 32, 31, &wrong);
        CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED, 32, 31, &right);
        CHECK(test, access_view_bench_text_is(expected[answer - 1u], answer == 3u, 77));
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_LOOKS_NOTED, 33, 31, &right);
        CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
    }
}

static void t_null_read_is_broken_or_quiet(ctest_t *test) {
    access_answered answered = {.call = {.ticket = {.conn = 77, .person = 1, .tool = 0, .caller = CALL_CALLER_PERSON}},
                                .outcome = ACCESS_LIST};
    acts_asked asked = {.asking_part = ACTS_PART_PEOPLE};
    access_view_bench_load_fixture();
    access_view_bench_set_null_read(0);
    access_view_bench_call(&answered, "", 0u);
    CHECK(test, access_view_bench_text_is("Refused: this could not be read or done.\n", true, 77));
    access_view_bench_set_null_read(8);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ASKED, 31, 20, &asked);
    CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 0u);
}

static void t_damaged_counts_and_bad_payload_stay_inside(ctest_t *test) {
    static const uint16_t list_tools[8] = {0, 1, 2, 9, 11, 13, 15, 16};
    access_answered bad_tail = {.call = {.ticket = {.conn = 77, .person = 1, .tool = 0, .caller = CALL_CALLER_PERSON}},
                                .text_bytes = 2, .outcome = ACCESS_LIST};
    access_view_bench_load_fixture();
    access_view_bench_call(&bad_tail, "", 0u);
    CHECK(test, access_view_bench_text_is("Refused: this could not be read or done.\n", true, 77));
    access_view_bench_corrupt_counts();
    for (uint32_t index = 0; index < 8u; index++) {
        access_view_bench_ask_list(list_tools[index], 1, CALL_CALLER_PERSON, 0);
        CHECK_EQ_U64(test, access_view_bench_get_book()->commits, 1u);
    }
}

CTEST_SUITE("access_view_answers",
            {"every_answer_has_its_text", t_every_answer_has_its_text},
            {"a_touch_is_answered_by_its_act", t_a_touch_is_answered_by_its_act},
            {"an_opener_is_answered_through_the_keyring", t_an_opener_is_answered_through_the_keyring},
            {"the_act_of_somebody_else_answers_nobody", t_the_act_of_somebody_else_answers_nobody},
            {"another_answer_ends_the_waiting", t_another_answer_ends_the_waiting},
            {"content_is_named_by_its_number", t_content_is_named_by_its_number},
            {"null_read_is_broken_or_quiet", t_null_read_is_broken_or_quiet},
            {"damaged_counts_and_bad_payload_stay_inside", t_damaged_counts_and_bad_payload_stay_inside})
