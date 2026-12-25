#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/ds/askbook/askbook.h"
#include "systems/notices/foryou/notice_kinds/notice_kinds.h"

enum { ALL_FACTS = 7, GAP_COUNT = 5, LOUD_COUNT = 6, REQUEST_COUNT = 5, SILENCE_OVER = NOTICE_KINDS_SILENCE_MOST + 1 };

typedef struct loud_pin {
    uint16_t number;
    uint32_t facts;
} loud_pin;

typedef struct name_pin {
    uint16_t number;
    const char *name;
} name_pin;

typedef struct request_pin {
    uint16_t number;
    askbook_kind request;
    const char *silence;
} request_pin;

static const loud_pin loud_pins[LOUD_COUNT] = {
    {NOTICE_KIND_IRREVERSIBLE_WAITS, NOTICERULE_FACT_NO_UNDO},
    {NOTICE_KIND_RELEASE_STOPPED, NOTICERULE_FACT_USERS_HURT},
    {NOTICE_KIND_ROLLBACK_FAILED, NOTICERULE_FACT_USERS_HURT | NOTICERULE_FACT_STANDSTILL},
    {NOTICE_KIND_NOTHING_LANDS, NOTICERULE_FACT_STANDSTILL},
    {NOTICE_KIND_KEY_MISUSED, NOTICERULE_FACT_USERS_HURT},
    {NOTICE_KIND_SERVER_SILENT, NOTICERULE_FACT_USERS_HURT | NOTICERULE_FACT_STANDSTILL},
};

static const name_pin name_pins[NOTICE_KINDS_COUNT] = {
    {1, "live_only_for_you"},       {2, "ready_for_review"},     {3, "examples_to_confirm"},
    {4, "mockups_to_look_at"},      {5, "priority_set"},         {6, "agent_question"},
    {7, "irreversible_waits"},      {10, "limit_used_too_fast"}, {11, "limit_used_too_slowly"},
    {12, "limit_used_up"},          {13, "limit_empty_early"},   {14, "reset_unused"},
    {15, "money_limit_reached"},    {18, "release_stopped"},     {19, "rollback_failed"},
    {20, "machine_lost"},           {21, "single_copy_left"},    {22, "disk_fills"},
    {23, "machine_heat"},           {24, "disk_wears_out"},      {25, "build_slower"},
    {26, "machine_doubted"},        {27, "capacity_short"},      {28, "piece_over_price"},
    {29, "usage_proposal"},         {30, "act_unknown_end"},     {31, "nothing_lands"},
    {32, "event_set_aside"},        {33, "key_misused"},         {34, "key_to_replace"},
    {35, "server_silent"},          {36, "copy_too_old"},        {37, "command_stuck"},
    {38, "asks_same_again"},        {40, "done"},                {41, "went_live"},
    {42, "failed_handled"},         {43, "explorer_find"},       {44, "oddity_investigated"},
    {45, "watcher_silent"},         {46, "list_full"},           {47, "kind_often_wrong"},
    {48, "too_many_sounds"},        {49, "no_phone_way"},        {50, "too_much_time"},
};

static const request_pin request_pins[REQUEST_COUNT] = {
    {NOTICE_KIND_LIVE_ONLY_FOR_YOU, ASKBOOK_LIVE_ONLY_FOR_YOU, "Nobody else gets it. It stays here until you answer."},
    {NOTICE_KIND_READY_FOR_REVIEW, ASKBOOK_APPROVE, "It stays here until you answer."},
    {NOTICE_KIND_EXAMPLES_TO_CONFIRM, ASKBOOK_CONFIRM_EXAMPLES,
     "After one day the work goes on and the examples stay marked \"not confirmed\"."},
    {NOTICE_KIND_MOCKUPS_TO_LOOK_AT, ASKBOOK_LOOK_AT_MOCKUPS,
     "After one day the first proposal is built and marked \"nobody has looked\"; the report has it under \"decided without you\"."},
    {NOTICE_KIND_AGENT_QUESTION, ASKBOOK_CHOOSE, "The question itself says what happens without an answer, and when."},
};

static const char *const waiting_words[] = {"until", " till ", "for ever", "forever", "as long as", "stays here", "waits here", "waits for you"};
static const char *const time_words[] = {"second", "minute", "hour", "day",      "night", "morning", "week",
                                         "month",  "after ", "reset", "tomorrow", "end of the wait"};

static char lowered[NOTICE_KINDS_SILENCE_MOST + 1];

static const uint16_t gap_numbers[GAP_COUNT] = {8, 9, 16, 17, 39};

static char silence_at_limit[NOTICE_KINDS_SILENCE_MOST + 1];
static char silence_over_limit[SILENCE_OVER + 1];

static const loud_pin *find_loud_pin(uint16_t number) {
    for (size_t index = 0; index < LOUD_COUNT; index++) {
        if (loud_pins[index].number == number) return &loud_pins[index];
    }
    return NULL;
}

static void check_loud_row(ctest_t *test, const notice_kind_row *row) {
    const loud_pin *pin = find_loud_pin(row->number);
    uint32_t expected = pin == NULL ? 0 : pin->facts;
    CHECK_EQ_U64(test, row->rule.may_claim, expected);
    for (uint32_t fact = 1; fact <= 4; fact *= 2) {
        noticerule_loudness level = noticerule_level(&row->rule, fact, 0);
        bool sounds = (expected & fact) != 0;
        CHECK_EQ_U64(test, level == NOTICERULE_NOW, sounds);
    }
}

static void t_every_kind_has_an_addressee_an_action_and_a_sentence_for_silence(ctest_t *test) {
    size_t count = 0;
    const notice_kind_row *rows = notice_kinds_all(&count);
    CHECK_EQ_U64(test, count, NOTICE_KINDS_COUNT);
    for (size_t index = 0; index < count; index++) {
        const notice_kind_row *row = &rows[index];
        CHECK(test, notice_kinds_row_ok(row));
        CHECK(test, row->rule.first >= NOTICERULE_STEP_AGENT && row->rule.first <= NOTICERULE_STEP_PERSON);
        CHECK(test, row->rule.action >= NOTICERULE_ACTION_NONE && row->rule.action <= NOTICERULE_ACTION_LOOK);
        CHECK(test, row->silence != NULL);
        size_t length = strlen(row->silence);
        CHECK(test, length > 0 && length <= NOTICE_KINDS_SILENCE_MOST);
    }
}

static void t_only_these_kinds_may_sound(ctest_t *test) {
    size_t count = 0;
    const notice_kind_row *rows = notice_kinds_all(&count);
    uint32_t seen_loud = 0;
    for (size_t index = 0; index < count; index++) {
        check_loud_row(test, &rows[index]);
        if (rows[index].rule.may_claim != 0) seen_loud++;
    }
    CHECK_EQ_U64(test, seen_loud, LOUD_COUNT);
}

static void t_live_only_for_you_goes_out_by_day_and_never_ends(ctest_t *test) {
    const notice_kind_row *row = notice_kinds_by_number(NOTICE_KIND_LIVE_ONLY_FOR_YOU);
    CHECK(test, row != NULL);
    CHECK_EQ_U64(test, row->number, 1);
    CHECK_EQ_STR(test, row->name, "live_only_for_you");
    CHECK(test, row->rule.at_once_by_day);
    CHECK_EQ_U64(test, row->rule.may_claim, 0);
    CHECK(test, noticerule_level(&row->rule, ALL_FACTS, 0) != NOTICERULE_NOW);
    CHECK_EQ_U64(test, row->rule.first, NOTICERULE_STEP_PERSON);
    CHECK_EQ_U64(test, row->ladder.steps[0], NOTICELADDER_PERSON);
    CHECK_EQ_U64(test, row->ladder.steps[1], NOTICELADDER_NOBODY);
    CHECK_EQ_U64(test, row->ladder.steps[2], NOTICELADDER_NOBODY);
    CHECK(test, !row->has_end);
    CHECK(test, !row->may_propose);
    CHECK_EQ_U64(test, row->opens, NOTICE_KINDS_OPEN_APPLICATION);
    CHECK_EQ_U64(test, row->door, NOTICE_KINDS_DOOR_REQUEST);
    CHECK_EQ_U64(test, row->answers.count, 3);
    CHECK_EQ_STR(test, row->answers.words[0], "to more people");
    CHECK_EQ_STR(test, row->answers.words[1], "send back");
    CHECK_EQ_STR(test, row->answers.words[2], "ask");
    CHECK(test, row->answers.words[3] == NULL && row->answers.words[4] == NULL);
    CHECK_EQ_STR(test, row->silence, "Nobody else gets it. It stays here until you answer.");
}

static void t_numbers_never_change(ctest_t *test) {
    size_t count = 0;
    const notice_kind_row *rows = notice_kinds_all(&count);
    CHECK_EQ_U64(test, count, NOTICE_KINDS_COUNT);
    uint16_t previous = 0;
    for (size_t index = 0; index < NOTICE_KINDS_COUNT; index++) {
        const notice_kind_row *row = notice_kinds_by_number(name_pins[index].number);
        CHECK(test, row != NULL);
        CHECK(test, row == &rows[index]);
        CHECK_EQ_U64(test, row->number, name_pins[index].number);
        CHECK_EQ_STR(test, row->name, name_pins[index].name);
        CHECK(test, row->number > previous);
        previous = row->number;
    }
    CHECK_EQ_U64(test, previous, NOTICE_KINDS_HIGHEST);
}

static void t_lookup_refuses_unknown_numbers(ctest_t *test) {
    CHECK(test, notice_kinds_by_number(0) == NULL);
    for (size_t index = 0; index < GAP_COUNT; index++) {
        CHECK(test, notice_kinds_by_number(gap_numbers[index]) == NULL);
    }
    CHECK(test, notice_kinds_by_number(NOTICE_KINDS_HIGHEST + 1) == NULL);
    CHECK(test, notice_kinds_by_number(UINT16_MAX) == NULL);
    CHECK(test, notice_kinds_all(NULL) != NULL);
}

static void check_bad_silence_and_rule(ctest_t *test, const notice_kind_row *good) {
    memset(silence_at_limit, 'a', NOTICE_KINDS_SILENCE_MOST);
    silence_at_limit[NOTICE_KINDS_SILENCE_MOST] = '\0';
    memset(silence_over_limit, 'a', SILENCE_OVER);
    silence_over_limit[SILENCE_OVER] = '\0';
    notice_kind_row copy = *good;
    copy.silence = silence_at_limit;
    CHECK(test, notice_kinds_row_ok(&copy));
    copy.silence = silence_over_limit;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy.silence = "";
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy.silence = NULL;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.first = 0;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.action = 0;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.action = NOTICERULE_ACTION_LOOK + 1;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.may_claim = 8;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.answer = NOTICERULE_WAY_LEAD;
    CHECK(test, !notice_kinds_row_ok(&copy));
}

static void check_bad_answers_and_door(ctest_t *test, const notice_kind_row *good) {
    notice_kind_row copy = *good;
    copy.answers.count = NOTICE_CHOICES_MOST;
    for (uint32_t index = 0; index < NOTICE_CHOICES_MOST; index++) copy.answers.words[index] = "yes";
    CHECK(test, notice_kinds_row_ok(&copy));
    copy.answers.count = NOTICE_CHOICES_MOST + 1;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.answers.words[1] = NULL;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.answers.words[1] = "";
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.answers.words[2] = "extra";
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.has_end = false;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.door = NOTICE_KINDS_DOOR_REQUEST;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.answers.count = 0;
    CHECK(test, !notice_kinds_row_ok(&copy));
}

static void check_bad_structure(ctest_t *test, const notice_kind_row *good) {
    CHECK(test, !notice_kinds_row_ok(NULL));
    notice_kind_row copy = *good;
    copy.number = 0;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.name = "";
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.name = NULL;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.ladder.steps[0] = NOTICELADDER_OWNERS;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.opens = NOTICE_KINDS_OPEN_APPLICATION + 1;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.may_propose = false;
    copy.door = NOTICE_KINDS_DOOR_REQUEST + 1;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.section = 0;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.section = NOTICE_SECTIONS + 1;
    CHECK(test, !notice_kinds_row_ok(&copy));
}

static void check_bad_ladder_door_and_action(ctest_t *test, const notice_kind_row *good) {
    notice_kind_row copy = *good;
    copy.ladder = (noticeladder_row){{NOTICELADDER_PERSON, NOTICELADDER_PERSON, NOTICELADDER_NOBODY}, {30, 0, 0}};
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.may_propose = false;
    copy.door = NOTICE_KINDS_DOOR_NONE;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.answers = (notice_kind_answers){0, {NULL}};
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.action = NOTICERULE_ACTION_NONE;
    CHECK(test, !notice_kinds_row_ok(&copy));
    copy = *good;
    copy.rule.action = NOTICERULE_ACTION_NONE;
    copy.rule.may_claim = NOTICERULE_FACT_USERS_HURT;
    copy.door = NOTICE_KINDS_DOOR_NONE;
    copy.answers = (notice_kind_answers){0, {NULL}};
    copy.may_propose = false;
    CHECK(test, !notice_kinds_row_ok(&copy));
}

static void t_invalid_rows_are_refused(ctest_t *test) {
    const notice_kind_row *good = notice_kinds_by_number(NOTICE_KIND_LIMIT_USED_TOO_FAST);
    CHECK(test, good != NULL);
    CHECK(test, notice_kinds_row_ok(good));
    check_bad_silence_and_rule(test, good);
    check_bad_answers_and_door(test, good);
    check_bad_structure(test, good);
    check_bad_ladder_door_and_action(test, good);
}

static void check_no_silence_end(ctest_t *test, uint16_t number, bool needs_touch) {
    const notice_kind_row *row = notice_kinds_by_number(number);
    CHECK(test, row != NULL);
    CHECK(test, !row->has_end);
    CHECK(test, !row->may_propose);
    if (needs_touch) CHECK_EQ_U64(test, row->rule.answer, NOTICERULE_WAY_TOUCH);
}

static void t_irreversible_and_money_never_end_by_silence(ctest_t *test) {
    check_no_silence_end(test, NOTICE_KIND_IRREVERSIBLE_WAITS, true);
    check_no_silence_end(test, NOTICE_KIND_MONEY_LIMIT_REACHED, false);
    check_no_silence_end(test, NOTICE_KIND_PIECE_OVER_PRICE, false);
    check_no_silence_end(test, NOTICE_KIND_ACT_UNKNOWN_END, false);
    check_no_silence_end(test, NOTICE_KIND_EVENT_SET_ASIDE, false);
}

static const char *lower_sentence(const char *text) {
    size_t length = strlen(text);
    if (length > NOTICE_KINDS_SILENCE_MOST) length = NOTICE_KINDS_SILENCE_MOST;
    for (size_t index = 0; index < length; index++) {
        lowered[index] = core_ascii_lower(text[index]);
    }
    lowered[length] = '\0';
    return lowered;
}

static bool has_any_word(const char *text, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (strstr(text, words[index]) != NULL) return true;
    }
    return false;
}

static void t_the_sentence_for_silence_fits_the_end_of_the_wait(ctest_t *test) {
    size_t count = 0;
    const notice_kind_row *rows = notice_kinds_all(&count);
    for (size_t index = 0; index < count; index++) {
        const char *sentence = lower_sentence(rows[index].silence);
        bool says_it_waits = has_any_word(sentence, waiting_words, sizeof waiting_words / sizeof waiting_words[0]);
        bool names_a_time = has_any_word(sentence, time_words, sizeof time_words / sizeof time_words[0]);
        CHECK(test, rows[index].has_end ? !says_it_waits : !names_a_time);
    }
}

static void t_a_kind_with_a_proposal_says_that_silence_takes_it(ctest_t *test) {
    size_t count = 0;
    size_t proposing = 0;
    const notice_kind_row *rows = notice_kinds_all(&count);
    for (size_t index = 0; index < count; index++) {
        if (!rows[index].may_propose) continue;
        proposing++;
        CHECK(test, strstr(rows[index].silence, "At the end of the wait the ") == rows[index].silence);
        CHECK(test, strstr(rows[index].silence, "proposed") != NULL);
    }
    CHECK_EQ_U64(test, proposing, 5);
    const notice_kind_row *fast = notice_kinds_by_number(NOTICE_KIND_LIMIT_USED_TOO_FAST);
    CHECK_EQ_STR(test, fast->answers.words[0], "slow down");
    CHECK_EQ_STR(test, fast->silence, "At the end of the wait the account is slowed down, as proposed.");
}

static void t_kinds_of_requests_end_as_the_request_does(ctest_t *test) {
    for (size_t index = 0; index < REQUEST_COUNT; index++) {
        const request_pin *pin = &request_pins[index];
        const notice_kind_row *row = notice_kinds_by_number(pin->number);
        askbook_question question = {.kind = pin->request, .undo = ASKBOOK_CAN_BE_UNDONE};
        CHECK_EQ_U64(test, row->door, NOTICE_KINDS_DOOR_REQUEST);
        CHECK(test, row->has_end == !askbook_waits(&question));
        CHECK(test, !row->may_propose);
        CHECK_EQ_STR(test, row->silence, pin->silence);
    }
}

CTEST_SUITE("notice_kinds",
            {"every_kind_has_an_addressee_an_action_and_a_sentence_for_silence",
             t_every_kind_has_an_addressee_an_action_and_a_sentence_for_silence},
            {"only_these_kinds_may_sound", t_only_these_kinds_may_sound},
            {"live_only_for_you_goes_out_by_day_and_never_ends", t_live_only_for_you_goes_out_by_day_and_never_ends},
            {"numbers_never_change", t_numbers_never_change},
            {"lookup_refuses_unknown_numbers", t_lookup_refuses_unknown_numbers},
            {"invalid_rows_are_refused", t_invalid_rows_are_refused},
            {"irreversible_and_money_never_end_by_silence", t_irreversible_and_money_never_end_by_silence},
            {"the_sentence_for_silence_fits_the_end_of_the_wait", t_the_sentence_for_silence_fits_the_end_of_the_wait},
            {"a_kind_with_a_proposal_says_that_silence_takes_it", t_a_kind_with_a_proposal_says_that_silence_takes_it},
            {"kinds_of_requests_end_as_the_request_does", t_kinds_of_requests_end_as_the_request_does})
