#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

typedef struct change {
    buildwork_kit_line line;
    const char *changes;
} change;

static buildwork_kit_record record;

static void expect_all(ctest_t *test, const change *changes, size_t count, bool want) {
    for (size_t index = 0; index < count; index++) {
        const char *line = buildwork_kit_good[changes[index].line];
        CHECK(test, buildwork_kit_is_sound_with(line, ""));
        CHECK_EQ_STR(test, buildwork_kit_is_sound_with(line, changes[index].changes) == want ? "" : changes[index].changes, "");
    }
}

static buildwork_answered answer_of(ctest_t *test, buildwork_kit_line line) {
    buildwork_answered answered = {0};
    CHECK(test, buildwork_kit_read(core_str_from_cstr(buildwork_kit_good[line]), &record));
    memcpy(&answered, record.bytes, sizeof answered);
    return answered;
}

static void t_green_needs_everything_and_no_red(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_GREEN, "red=1"},                {BUILDWORK_KIT_GREEN, "covered=33"},
        {BUILDWORK_KIT_GREEN, "required=35"},          {BUILDWORK_KIT_GREEN, "required=0 covered=0 ran=0 stored=0"},
        {BUILDWORK_KIT_GREEN, "ran=29"},               {BUILDWORK_KIT_GREEN, "stored=3"},
        {BUILDWORK_KIT_GREEN, "engine_class=1"},       {BUILDWORK_KIT_GREEN, "reason=3"},
        {BUILDWORK_KIT_GREEN, "fault=1"},              {BUILDWORK_KIT_JOINED, "engine_class=1"},
        {BUILDWORK_KIT_GREEN, "verdict=2"},            {BUILDWORK_KIT_GREEN, "verdict=3"},
        {BUILDWORK_KIT_GREEN, "verdict=4"},            {BUILDWORK_KIT_GREEN, "verdict=0"},
        {BUILDWORK_KIT_JOINED, "level=0"},             {BUILDWORK_KIT_JOINED, "engine_class=0"},
        {BUILDWORK_KIT_REPEAT, "verdict=1 red=0 reds=0 engine_class=0"},
    };
    static const change taken[] = {{BUILDWORK_KIT_GREEN, "engine_class=1 use=1"}, {BUILDWORK_KIT_GREEN, "ran=34 stored=0"},
                                   {BUILDWORK_KIT_GREEN, "ran=4294967295 stored=1"}, {BUILDWORK_KIT_REPEAT, "verdict=1 red=0 reds=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_red_has_a_red_and_the_others_have_a_cause(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_RED, "verdict=1"},              {BUILDWORK_KIT_RED, "required=0"},
        {BUILDWORK_KIT_RED, "reason=8"},               {BUILDWORK_KIT_RED, "fault=1"},
        {BUILDWORK_KIT_NOT_PROVEN, "reason=0"},        {BUILDWORK_KIT_NOT_PROVEN, "fault=1"},
        {BUILDWORK_KIT_FAULT, "fault=0"},              {BUILDWORK_KIT_FAULT, "reason=8"},
        {BUILDWORK_KIT_FAULT, "fault=0 reason=8"},     {BUILDWORK_KIT_NOT_PROVEN, "reason=0 fault=1"},
    };
    static const change taken[] = {{BUILDWORK_KIT_NOT_PROVEN, "reason=13"}, {BUILDWORK_KIT_NOT_PROVEN, "verdict=4 reason=0 fault=1"},
                                   {BUILDWORK_KIT_RED, "covered=1 ran=1"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_an_answer_names_its_question_engine_and_image(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_GREEN, "key=0"},
        {BUILDWORK_KIT_GREEN, "engine=0"},
        {BUILDWORK_KIT_GREEN, "image=0"},
    };
    static const change taken[] = {{BUILDWORK_KIT_GREEN, "details=0"}, {BUILDWORK_KIT_GREEN, "work=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_an_answer_made_now_has_a_text_and_a_try(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_GREEN, "answer=0"},     {BUILDWORK_KIT_RED, "level=0"},     {BUILDWORK_KIT_NOT_PROVEN, "engine_class=0"},
        {BUILDWORK_KIT_GREEN, "tries=0"},      {BUILDWORK_KIT_FAULT, "fault=2"},   {BUILDWORK_KIT_FAULT, "fault=6"},
        {BUILDWORK_KIT_GREEN, "repeats=1700"}, {BUILDWORK_KIT_FAULT, "answer=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
}

static void t_a_red_without_a_time_says_so(ctest_t *test) {
    static const change refused[] = {{BUILDWORK_KIT_RED, "first_red_ms=0"}, {BUILDWORK_KIT_GREEN, "verdict=2 red=1"}};
    static const change taken[] = {{BUILDWORK_KIT_RED, "first_red_ms=4294967295"}, {BUILDWORK_KIT_RED, "first_red_ms=1"},
                                   {BUILDWORK_KIT_GREEN, "verdict=2 red=1 first_red_ms=4294967295"},
                                   {BUILDWORK_KIT_GREEN, "first_red_ms=0"}, {BUILDWORK_KIT_NOT_PROVEN, "first_red_ms=0"},
                                   {BUILDWORK_KIT_FAULT, "first_red_ms=0"}, {BUILDWORK_KIT_REPEAT, "first_red_ms=0"},
                                   {BUILDWORK_KIT_JOINED, "verdict=2 red=1 first_red_ms=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_an_answer_out_of_the_book_ran_nothing(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_REPEAT, "repeats=0"},     {BUILDWORK_KIT_REPEAT, "ran=1"},          {BUILDWORK_KIT_REPEAT, "stored=1"},
        {BUILDWORK_KIT_REPEAT, "peak_bytes=1"},  {BUILDWORK_KIT_REPEAT, "first_red_ms=1"}, {BUILDWORK_KIT_REPEAT, "ended_ms=1"},
        {BUILDWORK_KIT_REPEAT, "waited_ms=0"},   {BUILDWORK_KIT_REPEAT, "tries=1"},        {BUILDWORK_KIT_REPEAT, "fresh=1 stored=0 covered=0"},
        {BUILDWORK_KIT_REPEAT, "fresh=1"},       {BUILDWORK_KIT_NOT_PROVEN, "made=2 repeats=5 tries=0 waited_ms=4294967295 ended_ms=0"},
        {BUILDWORK_KIT_FAULT, "made=2 repeats=5 tries=0 waited_ms=4294967295 ended_ms=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
}

static void t_an_answer_of_parts_has_no_text_of_its_own(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_JOINED, "answer=d:a"}, {BUILDWORK_KIT_JOINED, "details=d:l"},          {BUILDWORK_KIT_JOINED, "tries=1"},
        {BUILDWORK_KIT_JOINED, "repeats=5"},  {BUILDWORK_KIT_JOINED, "use=1"},
    };
    static const change taken[] = {{BUILDWORK_KIT_JOINED, "fresh=1"}, {BUILDWORK_KIT_JOINED, "verdict=4 fault=1 level=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_when_nobody_answered_nothing_is_said(ctest_t *test) {
    static const char *const said[] = {"answer=d:a", "details=d:l", "required=2",     "covered=2",  "red=1",     "ran=1",        "stored=1 fresh=0",
                                       "touched=1",  "peak_bytes=1", "first_red_ms=1", "ended_ms=1", "checks=1",  "level=1",      "engine_class=1",
                                       "machine=1",  "waited_ms=0", "repeats=5",      "fault=1",    "fault=1 tries=1"};
    static const change taken[] = {{BUILDWORK_KIT_NOBODY, "fault=1 tries=0"}, {BUILDWORK_KIT_NOBODY, "fault=2"},
                                   {BUILDWORK_KIT_NOBODY, "fault=6"}, {BUILDWORK_KIT_NOBODY, "verdict=3 fault=0 reason=1 tries=0"}};
    for (size_t index = 0; index < sizeof said / sizeof said[0]; index++) {
        change refused = {BUILDWORK_KIT_NOBODY, said[index]};
        expect_all(test, &refused, 1, false);
    }
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_fresh_answer_takes_nothing_from_a_store(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_GREEN, "fresh=1"},                       {BUILDWORK_KIT_RED, "fresh=1 stored=1"},
        {BUILDWORK_KIT_FAULT, "fresh=1 stored=1"},              {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=6"},
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=7"}, {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=8"},
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=10"}, {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=11"},
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=12"},
    };
    static const change taken[] = {{BUILDWORK_KIT_GREEN, "fresh=1 stored=0 ran=34"}, {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_fresh_answer_can_be_refused_before_its_store_is_looked_at(ctest_t *test) {
    static const change taken[] = {
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=1"}, {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=2"},
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=3"}, {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=4"},
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=5"}, {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=9"},
        {BUILDWORK_KIT_NOT_PROVEN, "fresh=1 stored=1 reason=13"},
    };
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_fresh_answer_of_parts_adds_up_what_they_took_from_a_store(ctest_t *test) {
    static const change refused[] = {{BUILDWORK_KIT_JOINED, "fresh=1 stored=5"}};
    static const change taken[] = {{BUILDWORK_KIT_JOINED, "fresh=1 stored=5 verdict=2 red=1"},
                                   {BUILDWORK_KIT_JOINED, "fresh=1 stored=5 verdict=3 reason=10"},
                                   {BUILDWORK_KIT_JOINED, "fresh=1 stored=5 verdict=4 fault=1"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static bool rows_are_sound(ctest_t *test, const char *rows) {
    static buildwork_kit_record other;
    buildwork_answered answered = answer_of(test, BUILDWORK_KIT_RED);
    static char line[BUILDWORK_NAME_MOST];
    size_t length = strlen(rows);
    CHECK(test, length + sizeof "1 answered reds=2 | " <= sizeof line);
    memcpy(line, "1 answered reds=2 | ", sizeof "1 answered reds=2 | ");
    memcpy(line + sizeof "1 answered reds=2 | " - 1, rows, length + 1);
    CHECK(test, buildwork_kit_read(core_str_from_cstr(line), &other));
    answered.reds = 2;
    return buildwork_answered_sound(&answered, (ev_bytes){.bytes = other.bytes + BUILDWORK_ANSWERED_BYTES, .len = 2 * BUILDWORK_RED_BYTES});
}

static void t_a_red_stands_once_for_each_status(ctest_t *test) {
    static const char *const refused[] = {"a/1/1/2 , a/1/2/2", "a/6/1/2 , b/1/1/2", "a/1/8/2 , b/1/1/2", "a/5/1/2 , b/1/1/2",
                                          "a/1/1/3 , b/1/1/2", "a/1/1/2 , 0/1/1/2", "a/1/1/2 , a/255/1/2"};
    static const char *const taken[] = {"a/1/1/2 , a/4/2/2", "a/1/7/2 , b/1/7/2", "a/5/0/2 , b/0/0/0", "a/0/1/2 , a/1/1/2"};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) CHECK(test, !rows_are_sound(test, refused[index]));
    for (size_t index = 0; index < sizeof taken / sizeof taken[0]; index++) CHECK(test, rows_are_sound(test, taken[index]));
}

static void t_the_rows_and_their_count_agree(ctest_t *test) {
    static const char many[] = "4300 answered key=d:k answer=d:a engine=d:e image=d:i asked=4200 required=2 covered=2 red=70 ran=2 project=1 reds=65 "
                               "first_red_ms=1 verdict=2 level=2 engine_class=1 made=1 kind=1 use=1 tries=1 why=1 | <65>";
    buildwork_answered answered = answer_of(test, BUILDWORK_KIT_RED);
    ev_bytes reds = {.bytes = record.bytes + BUILDWORK_ANSWERED_BYTES, .len = record.length - BUILDWORK_ANSWERED_BYTES};
    CHECK(test, buildwork_answered_sound(&answered, reds));
    answered.red = 2;
    CHECK(test, !buildwork_answered_sound(&answered, reds));
    answered.red = 9;
    CHECK(test, buildwork_answered_sound(&answered, reds));
    reds.len -= BUILDWORK_RED_BYTES;
    CHECK(test, !buildwork_answered_sound(&answered, reds));
    CHECK(test, buildwork_kit_read(core_str_from_cstr(many), &record));
    CHECK(test, buildwork_kit_is_valid(&record));
    CHECK(test, !buildwork_kit_is_sound(&record));
}

static void t_more_reds_than_fit_say_so(ctest_t *test) {
    static const char line[] = "4300 answered key=d:k answer=d:a engine=d:e image=d:i asked=4200 required=2 covered=2 ran=2 project=1 reds=64 "
                               "first_red_ms=1 verdict=2 level=2 engine_class=1 made=1 kind=1 use=1 tries=1 why=1 | <64>";
    buildwork_answered answered;
    CHECK(test, buildwork_kit_read(core_str_from_cstr(line), &record));
    memcpy(&answered, record.bytes, sizeof answered);
    buildwork_count_reds(&answered, 65, 65);
    CHECK_EQ_U64(test, answered.red, 65);
    CHECK_EQ_U64(test, answered.reds, 64);
    memcpy(record.bytes, &answered, sizeof answered);
    CHECK_EQ_U64(test, record.length - BUILDWORK_ANSWERED_BYTES, 64 * sizeof(buildwork_red));
    CHECK(test, buildwork_kit_is_valid(&record));
    CHECK(test, buildwork_kit_is_sound(&record));
    buildwork_count_reds(&answered, 64, 63);
    CHECK_EQ_U64(test, answered.red, 64);
    CHECK_EQ_U64(test, answered.reds, 63);
    buildwork_count_reds(&answered, 70000, 70000);
    CHECK_EQ_U64(test, answered.reds, 64);
}

static void t_an_unknown_code_passes_the_layout(ctest_t *test) {
    static const char *const codes[] = {"verdict=255", "reason=255", "level=255", "engine_class=255", "made=255",
                                        "fault=255",   "kind=255",   "use=255",   "why=255"};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        buildwork_answered answered = answer_of(test, BUILDWORK_KIT_GREEN);
        CHECK_EQ_U64(test, buildwork_verdict_shown(&answered), BUILDWORK_GREEN);
        CHECK(test, buildwork_kit_change(&record, codes[index]));
        CHECK(test, buildwork_kit_is_valid(&record));
        CHECK(test, !buildwork_kit_is_sound(&record));
        memcpy(&answered, record.bytes, sizeof answered);
        CHECK_EQ_STR(test, buildwork_verdict_shown(&answered) == BUILDWORK_NOT_KNOWN ? "" : codes[index], "");
    }
}

static void t_a_verdict_is_shown_as_it_can_be_known(ctest_t *test) {
    buildwork_answered answered = answer_of(test, BUILDWORK_KIT_GREEN);
    answered.red = 1;
    CHECK_EQ_U64(test, buildwork_verdict_shown(&answered), BUILDWORK_NOT_KNOWN);
    answered = answer_of(test, BUILDWORK_KIT_FAULT);
    answered.fault = 255;
    CHECK_EQ_U64(test, buildwork_verdict_shown(&answered), BUILDWORK_MACHINE_FAULT);
    answered = answer_of(test, BUILDWORK_KIT_RED);
    answered.why = 255;
    CHECK_EQ_U64(test, buildwork_verdict_shown(&answered), BUILDWORK_RED);
    answered.verdict = 0;
    CHECK_EQ_U64(test, buildwork_verdict_shown(&answered), BUILDWORK_NOT_KNOWN);
}

static uint8_t shown_with(ctest_t *test, const change *changed) {
    buildwork_answered answered = answer_of(test, changed->line);
    CHECK_EQ_U64(test, buildwork_verdict_shown(&answered), BUILDWORK_GREEN);
    CHECK(test, buildwork_kit_change(&record, changed->changes));
    memcpy(&answered, record.bytes, sizeof answered);
    return buildwork_verdict_shown(&answered);
}

static void t_green_is_shown_only_when_all_fields_are_sound(ctest_t *test) {
    static const change doubtful[] = {
        {BUILDWORK_KIT_GREEN, "made=4"},    {BUILDWORK_KIT_GREEN, "fresh=1"},   {BUILDWORK_KIT_GREEN, "answer=0"},
        {BUILDWORK_KIT_GREEN, "tries=0"},   {BUILDWORK_KIT_GREEN, "key=0"},     {BUILDWORK_KIT_GREEN, "engine=0"},
        {BUILDWORK_KIT_GREEN, "image=0"},   {BUILDWORK_KIT_GREEN, "repeats=5"}, {BUILDWORK_KIT_GREEN, "reds=1"},
        {BUILDWORK_KIT_JOINED, "tries=1"},  {BUILDWORK_KIT_JOINED, "level=0"},  {BUILDWORK_KIT_JOINED, "fresh=1 stored=5"},
    };
    static const change known[] = {{BUILDWORK_KIT_GREEN, "fresh=1 stored=0 ran=34"}, {BUILDWORK_KIT_JOINED, "fresh=1"}};
    for (size_t index = 0; index < sizeof doubtful / sizeof doubtful[0]; index++) {
        CHECK_EQ_STR(test, shown_with(test, &doubtful[index]) == BUILDWORK_NOT_KNOWN ? "" : doubtful[index].changes, "");
    }
    for (size_t index = 0; index < sizeof known / sizeof known[0]; index++) CHECK_EQ_U64(test, shown_with(test, &known[index]), BUILDWORK_GREEN);
}

static void t_every_code_has_a_first_and_a_last_number(ctest_t *test) {
    static const uint8_t low[BUILDWORK_CODES] = {1, 0, 0, 0, 1, 0, 1, 1, 1, 0};
    static const uint8_t high[BUILDWORK_CODES] = {4, 13, 3, 2, 4, 6, 4, 2, 10, 5};
    for (uint32_t code = BUILDWORK_CODE_VERDICT; code < BUILDWORK_CODES; code++) {
        for (uint32_t value = 0; value <= UINT8_MAX; value++) {
            bool want = value >= low[code] && value <= high[code];
            CHECK_EQ_I64(test, buildwork_code_known((buildwork_code)code, (uint8_t)value), want);
        }
    }
    CHECK(test, !buildwork_code_known(BUILDWORK_CODES, 1));
}

CTEST_SUITE("buildwork_read_answered",
            {"green_needs_everything_and_no_red", t_green_needs_everything_and_no_red},
            {"red_has_a_red_and_the_others_have_a_cause", t_red_has_a_red_and_the_others_have_a_cause},
            {"an_answer_names_its_question_engine_and_image", t_an_answer_names_its_question_engine_and_image},
            {"an_answer_made_now_has_a_text_and_a_try", t_an_answer_made_now_has_a_text_and_a_try},
            {"a_red_without_a_time_says_so", t_a_red_without_a_time_says_so},
            {"an_answer_out_of_the_book_ran_nothing", t_an_answer_out_of_the_book_ran_nothing},
            {"an_answer_of_parts_has_no_text_of_its_own", t_an_answer_of_parts_has_no_text_of_its_own},
            {"when_nobody_answered_nothing_is_said", t_when_nobody_answered_nothing_is_said},
            {"a_fresh_answer_takes_nothing_from_a_store", t_a_fresh_answer_takes_nothing_from_a_store},
            {"a_fresh_answer_can_be_refused_before_its_store_is_looked_at", t_a_fresh_answer_can_be_refused_before_its_store_is_looked_at},
            {"a_fresh_answer_of_parts_adds_up_what_they_took_from_a_store", t_a_fresh_answer_of_parts_adds_up_what_they_took_from_a_store},
            {"a_red_stands_once_for_each_status", t_a_red_stands_once_for_each_status},
            {"the_rows_and_their_count_agree", t_the_rows_and_their_count_agree},
            {"more_reds_than_fit_say_so", t_more_reds_than_fit_say_so},
            {"an_unknown_code_passes_the_layout", t_an_unknown_code_passes_the_layout},
            {"a_verdict_is_shown_as_it_can_be_known", t_a_verdict_is_shown_as_it_can_be_known},
            {"green_is_shown_only_when_all_fields_are_sound", t_green_is_shown_only_when_all_fields_are_sound},
            {"every_code_has_a_first_and_a_last_number", t_every_code_has_a_first_and_a_last_number})
