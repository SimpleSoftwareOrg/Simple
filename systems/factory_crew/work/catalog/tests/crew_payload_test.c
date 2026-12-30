#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/catalog/tests/crew_work_kit.h"

enum { CHOICES = 66, SPARE_BYTES = 100 };

static unsigned char payload[CREW_WORK_LARGEST + 1];

static const ev_entry *own(uint16_t index) {
    return crew_work_catalog.entries[index];
}

static void t_the_smallest_and_the_largest_record_are_valid(ctest_t *test) {
    for (uint16_t index = 0; index < CREW_WORK_OWN_ENTRIES; index++) {
        uint32_t least = crew_work_sample(own(index), false, payload);
        CHECK_EQ_I64(test, crew_work_verdict(own(index), payload, least), EVCAT_VALID);
        CHECK_EQ_I64(test, crew_work_verdict(own(index), payload, own(index)->fixed_bytes - 1u), EVCAT_SHORT);
        CHECK(test, crew_work_verdict(own(index), payload, least + 1u) != EVCAT_VALID);
        uint32_t most = crew_work_sample(own(index), true, payload);
        CHECK_EQ_U64(test, most, evcat_payload_max(own(index)));
        CHECK_EQ_I64(test, crew_work_verdict(own(index), payload, most), EVCAT_VALID);
        CHECK(test, crew_work_verdict(own(index), payload, most - 1u) != EVCAT_VALID);
        CHECK_EQ_I64(test, crew_work_verdict(own(index), payload, most + 1u), EVCAT_LONG);
    }
}

static uint32_t expect_spare_is_zero(ctest_t *test, const ev_entry *entry, const ev_field *field) {
    if (field->role != EV_RESERVED) return 0;
    for (uint32_t byte = 0; byte < field->count; byte++) {
        uint32_t length = crew_work_sample(entry, true, payload);
        payload[field->offset + byte] = 1;
        CHECK_EQ_I64(test, crew_work_verdict(entry, payload, length), EVCAT_NOT_ZERO);
    }
    return field->count;
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    uint32_t seen = 0;
    for (uint16_t index = 0; index < CREW_WORK_OWN_ENTRIES; index++) {
        for (uint16_t place = 0; place < own(index)->field_count; place++) {
            seen += expect_spare_is_zero(test, own(index), &own(index)->fields[place]);
        }
    }
    CHECK_EQ_U64(test, seen, SPARE_BYTES);
}

static void expect_refused(ctest_t *test, const ev_entry *entry, const ev_field *field, uint64_t value) {
    (void)crew_work_sample(entry, true, payload);
    crew_work_put(payload, field, value);
    CHECK_EQ_I64(test, evcat_values(entry, payload, entry->fixed_bytes), EVCAT_OUT_OF_RANGE);
}

static void expect_bounds(ctest_t *test, const ev_entry *entry, const ev_field *field) {
    CHECK(test, field->bounded);
    CHECK(test, field->low >= 0 && field->low <= field->high);
    CHECK(test, field->high < UINT8_MAX || strstr(field->name, "_seal") != NULL);
    if (field->low > 0) expect_refused(test, entry, field, 0);
    if (field->high < UINT8_MAX) expect_refused(test, entry, field, (uint64_t)field->high + 1u);
}

static void t_every_choice_has_bounds(ctest_t *test) {
    uint32_t seen = 0;
    for (uint16_t index = 0; index < CREW_WORK_OWN_ENTRIES; index++) {
        for (uint16_t place = 0; place < own(index)->field_count; place++) {
            const ev_field *field = &own(index)->fields[place];
            if (!crew_work_is_choice(field)) continue;
            expect_bounds(test, own(index), field);
            seen++;
        }
    }
    CHECK_EQ_U64(test, seen, CHOICES);
}

static crew_seat_given whole_seat(void) {
    return (crew_seat_given){.asked = 40, .item = 7, .goal = 5, .account = 3, .person = 2, .model_bytes = 5,
                             .job = CREW_JOB_CODER, .work_class = CREW_PLAIN, .program = CREW_CLAUDE_CODE,
                             .effort = CREW_EFFORT_HIGH, .reason = CREW_GIVEN_FIRST};
}

static evcat_validity verdict_of_seat(const crew_seat_given *seat) {
    memcpy(payload, seat, sizeof *seat);
    memcpy(payload + sizeof *seat, "model", 5);
    return crew_work_verdict(&crew_seat_given_entry, payload, sizeof *seat + 5u);
}

static void t_r1_a_seat_without_an_owner_is_refused(ctest_t *test) {
    static const size_t owners[] = {offsetof(crew_seat_given, item), offsetof(crew_seat_given, goal),
                                    offsetof(crew_seat_given, account), offsetof(crew_seat_given, person)};
    crew_seat_given seat = whole_seat();
    CHECK_EQ_I64(test, verdict_of_seat(&seat), EVCAT_VALID);
    for (size_t index = 0; index < sizeof owners / sizeof owners[0]; index++) {
        seat = whole_seat();
        memset((unsigned char *)&seat + owners[index], 0, sizeof seat.item);
        CHECK_EQ_I64(test, verdict_of_seat(&seat), EVCAT_OUT_OF_RANGE);
    }
}

static void t_the_factorys_own_work_has_a_person(ctest_t *test) {
    crew_seat_given seat = whole_seat();
    seat.own_work = 1;
    CHECK_EQ_I64(test, verdict_of_seat(&seat), EVCAT_VALID);
    seat.person = 0;
    CHECK_EQ_I64(test, verdict_of_seat(&seat), EVCAT_OUT_OF_RANGE);
}

static void t_a_question_for_a_seat_names_item_goal_and_person(ctest_t *test) {
    static const size_t owners[] = {offsetof(crew_seat_asked, item), offsetof(crew_seat_asked, goal),
                                    offsetof(crew_seat_asked, person)};
    for (size_t index = 0; index < sizeof owners / sizeof owners[0]; index++) {
        uint32_t length = crew_work_sample(&crew_seat_asked_entry, true, payload);
        memset(payload + owners[index], 0, sizeof(uint64_t));
        CHECK_EQ_I64(test, crew_work_verdict(&crew_seat_asked_entry, payload, length), EVCAT_OUT_OF_RANGE);
    }
}

static void t_a_job_that_does_not_exist_yet_fits(ctest_t *test) {
    crew_seat_given seat = whole_seat();
    seat.job = 32;
    CHECK_EQ_I64(test, verdict_of_seat(&seat), EVCAT_VALID);
    seat.job = 33;
    CHECK_EQ_I64(test, verdict_of_seat(&seat), EVCAT_OUT_OF_RANGE);
}

typedef struct crew_limit_book {
    uint32_t used[CREW_WINDOW_MONTH + 1][CREW_LIMIT_GOOGLE_OTHERS + 1];
    uint8_t pace[CREW_WINDOW_MONTH + 1][CREW_LIMIT_GOOGLE_OTHERS + 1];
} crew_limit_book;

static void fold_limit(ctest_t *test, crew_limit_book *book, const crew_limit_seen *seen) {
    crew_limit_seen kept;
    memcpy(payload, seen, sizeof *seen);
    CHECK_EQ_I64(test, crew_work_verdict(&crew_limit_seen_entry, payload, sizeof *seen), EVCAT_VALID);
    memcpy(&kept, payload, sizeof kept);
    book->used[kept.window][kept.limit_group] = kept.used_ppm;
}

static void fold_pace(ctest_t *test, crew_limit_book *book, const crew_pace_changed *pace) {
    crew_pace_changed kept;
    memcpy(payload, pace, sizeof *pace);
    CHECK_EQ_I64(test, crew_work_verdict(&crew_pace_changed_entry, payload, sizeof *pace), EVCAT_VALID);
    memcpy(&kept, payload, sizeof kept);
    book->pace[kept.window][kept.limit_group] = kept.state;
}

static void expect_two_paces(ctest_t *test, crew_limit_book *book) {
    crew_pace_changed pace = {.account = 3, .owner = 2, .window = CREW_WINDOW_WEEK, .state = CREW_PACE_FAST,
                              .limit_group = CREW_LIMIT_GOOGLE_GEMINI};
    fold_pace(test, book, &pace);
    pace.state = CREW_PACE_SLOW;
    pace.limit_group = CREW_LIMIT_GOOGLE_OTHERS;
    fold_pace(test, book, &pace);
    CHECK_EQ_U64(test, book->pace[CREW_WINDOW_WEEK][CREW_LIMIT_GOOGLE_GEMINI], CREW_PACE_FAST);
    CHECK_EQ_U64(test, book->pace[CREW_WINDOW_WEEK][CREW_LIMIT_GOOGLE_OTHERS], CREW_PACE_SLOW);
}

static void t_two_weekly_limits_of_one_account_stay_two(ctest_t *test) {
    crew_limit_book book = {0};
    crew_limit_seen seen = {.account = 3, .used_ppm = 1000000, .window = CREW_WINDOW_WEEK, .state = CREW_LIMIT_EMPTY,
                            .known = CREW_LIMIT_KNOWN_USED, .source = CREW_FROM_USAGE, .limit_group = CREW_LIMIT_GOOGLE_GEMINI};
    fold_limit(test, &book, &seen);
    seen.used_ppm = 20000;
    seen.state = CREW_LIMIT_LASTS;
    seen.limit_group = CREW_LIMIT_GOOGLE_OTHERS;
    fold_limit(test, &book, &seen);
    CHECK_EQ_U64(test, book.used[CREW_WINDOW_WEEK][CREW_LIMIT_GOOGLE_GEMINI], 1000000);
    CHECK_EQ_U64(test, book.used[CREW_WINDOW_WEEK][CREW_LIMIT_GOOGLE_OTHERS], 20000);
    expect_two_paces(test, &book);
}

static evcat_validity verdict_of_amount(const crew_purse_used *used) {
    memcpy(payload, used, sizeof *used);
    return crew_work_verdict(&crew_purse_used_entry, payload, sizeof *used);
}

static void t_every_amount_has_the_number_of_its_answer(ctest_t *test) {
    crew_purse_used used = {.purse = 4, .run = 9, .answer = 1, .amount = 50, .basis = CREW_AMOUNT_COMPUTED};
    CHECK_EQ_I64(test, verdict_of_amount(&used), EVCAT_VALID);
    used.answer = 0;
    CHECK_EQ_I64(test, verdict_of_amount(&used), EVCAT_OUT_OF_RANGE);
}

static void t_an_amount_of_the_whole_run_has_the_largest_answer(ctest_t *test) {
    crew_purse_used used = {.purse = 4, .run = 9, .answer = CREW_ANSWER_WHOLE_RUN, .amount = 50, .basis = CREW_AMOUNT_TOLD};
    CHECK_EQ_I64(test, verdict_of_amount(&used), EVCAT_VALID);
    used.answer = CREW_ANSWER_WHOLE_RUN + 1u;
    CHECK_EQ_I64(test, verdict_of_amount(&used), EVCAT_OUT_OF_RANGE);
}

static void t_a_bill_has_the_number_of_the_request_that_noted_it(ctest_t *test) {
    crew_purse_used bill = {.purse = 4, .amount = 50, .basis = CREW_AMOUNT_BILL};
    CHECK_EQ_I64(test, verdict_of_amount(&bill), EVCAT_OUT_OF_RANGE);
    bill.answer = 70;
    CHECK_EQ_I64(test, verdict_of_amount(&bill), EVCAT_VALID);
}

static void t_the_longest_name_of_an_account_fits_when_it_is_sealed(ctest_t *test) {
    enum { RANDOM_BYTES = 12, SUM_BYTES = 16 };
    CHECK_EQ_U64(test, crew_account_added_entry.tail_max_bytes, CREW_NAME_MOST + CREW_SEAL_ROOM);
    CHECK(test, CREW_NAME_MOST + RANDOM_BYTES + SUM_BYTES <= CREW_NAME_HELD_MOST);
    CHECK(test, CREW_NAME_HELD_MOST <= CREW_TEXT_MOST);
}

CTEST_SUITE("crew_payload",
            {"the_smallest_and_the_largest_record_are_valid", t_the_smallest_and_the_largest_record_are_valid},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero},
            {"every_choice_has_bounds", t_every_choice_has_bounds},
            {"r1_a_seat_without_an_owner_is_refused", t_r1_a_seat_without_an_owner_is_refused},
            {"the_factorys_own_work_has_a_person", t_the_factorys_own_work_has_a_person},
            {"a_question_for_a_seat_names_item_goal_and_person", t_a_question_for_a_seat_names_item_goal_and_person},
            {"a_job_that_does_not_exist_yet_fits", t_a_job_that_does_not_exist_yet_fits},
            {"two_weekly_limits_of_one_account_stay_two", t_two_weekly_limits_of_one_account_stay_two},
            {"every_amount_has_the_number_of_its_answer", t_every_amount_has_the_number_of_its_answer},
            {"an_amount_of_the_whole_run_has_the_largest_answer", t_an_amount_of_the_whole_run_has_the_largest_answer},
            {"a_bill_has_the_number_of_the_request_that_noted_it", t_a_bill_has_the_number_of_the_request_that_noted_it},
            {"the_longest_name_of_an_account_fits_when_it_is_sealed", t_the_longest_name_of_an_account_fits_when_it_is_sealed})
