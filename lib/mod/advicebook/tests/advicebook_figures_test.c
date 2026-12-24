#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/tests/advicebook_bench.h"

enum { NAME_ROOM = ADVICEBOOK_NAME_MOST + 2, TEXT_ROOM = ADVICEBOOK_TEXT_MOST + 2 };

static char name_most[NAME_ROOM];
static char sentence_most[TEXT_ROOM];

static const ev_field *field_of(const ev_entry *entry, const char *name) {
    for (uint16_t index = 0; index < entry->field_count; index++) {
        if (strcmp(entry->fields[index].name, name) == 0) return &entry->fields[index];
    }
    return NULL;
}

static void expect_one_day_field(ctest_t *test, const ev_entry *entry) {
    const ev_field *field = field_of(entry, "figures.most_people_on_one_day");
    CHECK(test, field != NULL);
    if (field == NULL) return;
    CHECK(test, field->bounded);
    CHECK_EQ_I64(test, field->low, 0);
    CHECK_EQ_I64(test, field->high, 65536);
}

static void expect_refused(ctest_t *test, const advicebook_bench_advice *advice, advicebook_asking why) {
    uint32_t refused = advicebook_bench_book()->refused;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(advice, advicebook_bench_t0), why);
    CHECK_EQ_U64(test, advicebook_bench_ask(advice, advicebook_bench_t0), 0);
    CHECK_EQ_U64(test, advicebook_bench_book()->refused, refused + 1);
    CHECK_EQ_I64(test, advicebook_bench_fold_made(advice, evtest_next_seq(&advicebook_bench_kit()->bench)), EVTEST_OK);
    CHECK_EQ_U64(test, advicebook_bench_book()->refused, refused + 2);
}

static void t_the_field_people_is_for_one_day(ctest_t *test) {
    static const uint32_t good[] = {0, 5, 65536};
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    expect_one_day_field(test, &advicebook_found_entry);
    expect_one_day_field(test, &advicebook_made_entry);
    for (uint32_t people = 1; people < 5; people++) {
        advice.figures.most_people_on_one_day = people;
        for (uint8_t mark = ADVICEBOOK_PEOPLE_COUNTED; mark <= ADVICEBOOK_PEOPLE_NOT_COUNTED; mark++) {
            advice.figures.people_known = mark;
            expect_refused(test, &advice, ADVICEBOOK_PEOPLE_TOO_FEW);
        }
    }
    advice.figures.most_people_on_one_day = 65537;
    CHECK_EQ_I64(test, advicebook_bench_find(&advice, advicebook_bench_t0), EVTEST_INVALID);
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 0);
    for (uint32_t index = 0; index < 3; index++) {
        advicebook_bench_advice next = advicebook_bench_numbered(index);
        next.figures.most_people_on_one_day = good[index];
        next.figures.people_known = good[index] == 0 ? ADVICEBOOK_PEOPLE_FEW : ADVICEBOOK_PEOPLE_COUNTED;
        CHECK(test, advicebook_bench_ask(&next, advicebook_bench_t0) != 0);
    }
    CHECK_EQ_U64(test, advicebook_bench_count(ADVICEBOOK_OPEN), 3);
}

static void t_not_counted_is_not_the_same_as_few(ctest_t *test) {
    static const uint8_t marks[] = {ADVICEBOOK_PEOPLE_FEW, ADVICEBOOK_PEOPLE_NOT_COUNTED};
    CHECK(test, advicebook_bench_open());
    for (uint32_t index = 0; index < sizeof marks; index++) {
        advicebook_bench_advice advice = advicebook_bench_numbered(index);
        uint64_t number;
        advice.figures.people_known = marks[index];
        expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
        advice.figures.most_people_on_one_day = 0;
        number = advicebook_bench_ask(&advice, advicebook_bench_t0);
        CHECK(test, advicebook_find(advicebook_bench_book(), number) != NULL);
        if (advicebook_find(advicebook_bench_book(), number) == NULL) return;
        CHECK_EQ_U64(test, advicebook_find(advicebook_bench_book(), number)->made.figures.people_known, marks[index]);
    }
}

static void t_counted_needs_a_number_and_no_mark_is_refused(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    advice.figures.most_people_on_one_day = 0;
    expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
    advice.figures.people_known = 0;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_FIGURES);
    advice.figures.people_known = ADVICEBOOK_PEOPLE_NOT_COUNTED + 1;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_FIGURES);
}

static void t_no_more_cases_than_were_looked_at(ctest_t *test) {
    static const uint32_t good[][2] = {{0, 0}, {0, 900}, {60, 900}, {900, 900}, {UINT32_MAX, UINT32_MAX}};
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    advice.figures.cases = 901;
    advice.figures.cases_of = 900;
    expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
    advice.figures.cases = 1;
    advice.figures.cases_of = 0;
    expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
    for (uint32_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        advice.figures.cases = good[index][0];
        advice.figures.cases_of = good[index][1];
        CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_IS_NEW);
    }
}

static void t_a_proposal_names_its_project(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    advice.figures.project = 0;
    CHECK_EQ_I64(test, advicebook_bench_find(&advice, advicebook_bench_t0), EVTEST_INVALID);
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_FIGURES);
    advice.figures.project = UINT32_MAX;
    advice.figures.version = 0;
    CHECK(test, advicebook_bench_ask(&advice, advicebook_bench_t0) != 0);
}

static void t_days_that_cannot_be_are_refused(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    advice.figures.days_used = 29;
    expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
    advice.figures.days_used = 0;
    advice.figures.first_day = advice.figures.last_day + 1;
    expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
    advice.figures.first_day = advice.figures.last_day;
    advice.figures.days_used = 1;
    CHECK(test, advicebook_bench_ask(&advice, advicebook_bench_t0) != 0);
    advice = advicebook_bench_usual("orders", "print_one");
    advice.figures.days_used = 28;
    CHECK(test, advicebook_bench_ask(&advice, advicebook_bench_t0) != 0);
}

static void t_only_rare_comes_without_a_number(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual("orders", "print_all");
    CHECK(test, advicebook_bench_open());
    advice.figures.uses_known = ADVICEBOOK_USES_ONLY_RARE;
    expect_refused(test, &advice, ADVICEBOOK_BAD_FIGURES);
    advice.figures.uses = 0;
    CHECK(test, advicebook_bench_ask(&advice, advicebook_bench_t0) != 0);
}

static void t_a_kind_or_a_mark_that_is_not_known_is_refused(ctest_t *test) {
    const advicebook_bench_advice good = advicebook_bench_usual("orders", "print_all");
    advicebook_bench_advice advice = good;
    CHECK(test, advicebook_bench_open());
    advice.figures.kind = 0;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_FIGURES);
    advice.figures.kind = ADVICEBOOK_BROKEN_OFF + 1;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_FIGURES);
    advice = good;
    advice.figures.uses_known = 0;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_FIGURES);
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&good, advicebook_bench_t0), ADVICEBOOK_IS_NEW);
}

static void t_the_texts_fit_up_to_their_limits(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual(name_most, name_most);
    memset(name_most, 'n', sizeof name_most);
    memset(sentence_most, 's', sizeof sentence_most);
    name_most[ADVICEBOOK_NAME_MOST] = '\0';
    sentence_most[ADVICEBOOK_TEXT_MOST - 2 * ADVICEBOOK_NAME_MOST] = '\0';
    advice.sentence = sentence_most;
    CHECK(test, advicebook_bench_open());
    CHECK(test, advicebook_bench_ask(&advice, advicebook_bench_t0) != 0);
    advice.element = "";
    sentence_most[ADVICEBOOK_TEXT_MOST - 2 * ADVICEBOOK_NAME_MOST] = 's';
    sentence_most[ADVICEBOOK_TEXT_MOST - ADVICEBOOK_NAME_MOST + 1] = '\0';
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
    advice = advicebook_bench_usual("orders", "print_all");
    advice.screen = "";
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
    advice.screen = "orders";
    advice.sentence = "";
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
}

static void t_a_name_over_its_limit_is_refused(ctest_t *test) {
    advicebook_bench_advice advice = advicebook_bench_usual(name_most, "print_all");
    memset(name_most, 'n', sizeof name_most);
    name_most[ADVICEBOOK_NAME_MOST + 1] = '\0';
    CHECK(test, advicebook_bench_open());
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
    advice.screen = "orders";
    advice.element = name_most;
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
    name_most[ADVICEBOOK_NAME_MOST] = '\0';
    CHECK_EQ_I64(test, advicebook_bench_may_ask(&advice, advicebook_bench_t0), ADVICEBOOK_IS_NEW);
}

static void t_lengths_that_do_not_fit_the_text_are_refused(ctest_t *test) {
    static const unsigned char text[] = "ordersprint_allWords.";
    advicebook_found event = {.figures = advicebook_bench_usual("", "").figures};
    ev_bytes tail = {.bytes = text, .len = sizeof text - 1};
    CHECK(test, advicebook_bench_open());
    event.figures.screen_bytes = 6;
    event.figures.element_bytes = 9;
    event.figures.sentence_bytes = 6;
    CHECK_EQ_I64(test, advicebook_may_ask(advicebook_bench_book(), &event, tail, advicebook_bench_t0), ADVICEBOOK_IS_NEW);
    CHECK(test, advicebook_made_of(&event, tail, 1).digest != 0);
    event.figures.sentence_bytes = 7;
    CHECK_EQ_I64(test, advicebook_may_ask(advicebook_bench_book(), &event, tail, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
    CHECK_EQ_U64(test, advicebook_made_of(&event, tail, 1).digest, 0);
    event.figures.sentence_bytes = 5;
    CHECK_EQ_I64(test, advicebook_may_ask(advicebook_bench_book(), &event, tail, advicebook_bench_t0), ADVICEBOOK_BAD_TEXT);
}

CTEST_SUITE("advicebook_figures",
            {"the_field_people_is_for_one_day", t_the_field_people_is_for_one_day},
            {"not_counted_is_not_the_same_as_few", t_not_counted_is_not_the_same_as_few},
            {"counted_needs_a_number_and_no_mark_is_refused", t_counted_needs_a_number_and_no_mark_is_refused},
            {"no_more_cases_than_were_looked_at", t_no_more_cases_than_were_looked_at},
            {"a_proposal_names_its_project", t_a_proposal_names_its_project},
            {"days_that_cannot_be_are_refused", t_days_that_cannot_be_are_refused},
            {"only_rare_comes_without_a_number", t_only_rare_comes_without_a_number},
            {"a_kind_or_a_mark_that_is_not_known_is_refused", t_a_kind_or_a_mark_that_is_not_known_is_refused},
            {"the_texts_fit_up_to_their_limits", t_the_texts_fit_up_to_their_limits},
            {"a_name_over_its_limit_is_refused", t_a_name_over_its_limit_is_refused},
            {"lengths_that_do_not_fit_the_text_are_refused", t_lengths_that_do_not_fit_the_text_are_refused})
