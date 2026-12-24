#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/tests/itembook_kit.h"
#include "lib/ds/slotindex/slotindex.h"

enum { NUMBER = 77, PROJECT = 3, SORT = 2, LATER = 5000, EARLY = 5, STEP = 10, FAR_NUMBER = 1000000 };

static const uint64_t month_ms = 2592000000u;

static const itembook *g_book;

static uint32_t bucket_of(uint64_t number) {
    unsigned char bytes[sizeof number];
    memcpy(bytes, &number, sizeof bytes);
    return slotindex_of_bytes(bytes, sizeof bytes);
}

static itembook_answer enter(uint64_t seq, const itembook_cause *cause) {
    itembook_item item = itembook_kit_item(seq, 0);
    item.cause = cause->number;
    item.project = cause->project;
    item.cause_kind = cause->kind;
    return itembook_kit_enter(&item);
}

static void enter_and_close(uint64_t seq, const itembook_cause *cause, uint64_t time_ms) {
    enter(seq, cause);
    itembook_kit_close_at(seq, time_ms);
}

static uint64_t known_at(const itembook_cause *cause, uint64_t now_ms) {
    return itembook_knows(g_book, cause, now_ms).item.seq;
}

static void three_are_told_apart(ctest_t *test, const itembook_cause *first, const itembook_cause *second, const itembook_cause *third) {
    g_book = itembook_kit_begin(KIT_FEW);
    CHECK_EQ_U64(test, enter(1, first).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, known_at(second, KIT_TIME), 0);
    CHECK_EQ_U64(test, enter(2, second).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, enter(3, first).there.seq, 1);
    CHECK_EQ_U64(test, enter(3, second).there.seq, 2);
    itembook_kit_close(1);
    CHECK_EQ_U64(test, known_at(third, KIT_TIME), 0);
    itembook_kit_close(2);
    CHECK_EQ_U64(test, known_at(first, KIT_TIME), 1);
    CHECK_EQ_U64(test, known_at(second, KIT_TIME), 2);
    CHECK_EQ_U64(test, known_at(third, KIT_TIME), 0);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), 2);
}

static void t_the_same_number_in_two_projects_is_two_causes(ctest_t *test) {
    itembook_cause first = {.number = NUMBER, .project = PROJECT, .kind = SORT};
    itembook_cause second = {.number = NUMBER, .project = PROJECT + 1, .kind = SORT};
    itembook_cause third = {.number = NUMBER, .project = UINT32_MAX, .kind = SORT};
    three_are_told_apart(test, &first, &second, &third);
}

static void t_the_same_number_of_two_kinds_is_two_causes(ctest_t *test) {
    itembook_cause first = {.number = NUMBER, .project = PROJECT, .kind = SORT};
    itembook_cause second = {.number = NUMBER, .project = PROJECT, .kind = 0};
    itembook_cause third = {.number = NUMBER, .project = PROJECT, .kind = UINT8_MAX};
    three_are_told_apart(test, &first, &second, &third);
}

static uint64_t next_in_bucket(uint64_t number) {
    uint64_t next = number + 1u;
    while (bucket_of(next) != bucket_of(number)) next++;
    return next;
}

static void t_two_numbers_in_one_bucket_are_two_causes(ctest_t *test) {
    itembook_cause first = {.number = NUMBER, .project = PROJECT, .kind = SORT};
    itembook_cause second = first;
    itembook_cause third = first;
    second.number = next_in_bucket(first.number);
    third.number = next_in_bucket(second.number);
    three_are_told_apart(test, &first, &second, &third);
}

static void t_a_cause_is_known_for_30_days_and_not_longer(ctest_t *test) {
    itembook_cause cause = {.number = NUMBER, .project = PROJECT, .kind = SORT};
    g_book = itembook_kit_begin(KIT_FEW);
    CHECK_EQ_U64(test, known_at(&cause, 0), 0);
    enter_and_close(1, &cause, KIT_TIME);
    CHECK_EQ_U64(test, itembook_sweep(g_book, KIT_TIME + month_ms), 1);
    CHECK(test, itembook_kit_row(1) == NULL);
    CHECK_EQ_U64(test, known_at(&cause, 0), 1);
    CHECK_EQ_U64(test, known_at(&cause, KIT_TIME), 1);
    CHECK_EQ_U64(test, known_at(&cause, KIT_TIME + month_ms), 1);
    CHECK_EQ_U64(test, known_at(&cause, KIT_TIME + month_ms + 1u), 0);
    CHECK_EQ_U64(test, known_at(&cause, UINT64_MAX), 0);
}

static itembook_how known_how(const itembook_cause *cause) {
    return itembook_knows(g_book, cause, KIT_TIME).how;
}

static void t_a_known_cause_says_how_it_ended(ctest_t *test) {
    g_book = itembook_kit_begin(KIT_FEW);
    for (uint32_t how = ITEMBOOK_APPROVED; how <= ITEMBOOK_ALREADY_DONE; how++) {
        itembook_cause cause = {.number = how, .project = PROJECT};
        itembook_close fact = {.item = {.seq = how}, .time_ms = KIT_TIME, .how = (itembook_how)how};
        enter(how, &cause);
        CHECK_EQ_U64(test, known_how(&cause), ITEMBOOK_OPEN);
        itembook_closed(g_book, &fact);
        CHECK_EQ_U64(test, known_how(&cause), how);
        CHECK_EQ_U64(test, known_at(&cause, KIT_TIME), how);
    }
}

static void t_the_open_item_and_then_the_last_close_count(ctest_t *test) {
    itembook_cause cause = {.number = NUMBER, .project = PROJECT, .kind = SORT};
    g_book = itembook_kit_begin(KIT_FEW);
    enter_and_close(1, &cause, KIT_TIME);
    CHECK_EQ_U64(test, enter(2, &cause).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, known_at(&cause, UINT64_MAX), 2);
    itembook_kit_close_at(2, LATER);
    CHECK_EQ_U64(test, known_at(&cause, LATER + month_ms), 2);
    CHECK_EQ_U64(test, known_at(&cause, LATER + month_ms + 1u), 0);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), 1);
}

static void t_a_late_older_close_does_not_shorten_the_30_days(ctest_t *test) {
    itembook_cause cause = {.number = NUMBER, .project = PROJECT, .kind = SORT};
    g_book = itembook_kit_begin(KIT_FEW);
    enter_and_close(1, &cause, LATER);
    enter_and_close(2, &cause, LATER - 1);
    CHECK_EQ_U64(test, known_at(&cause, LATER + month_ms), 1);
    CHECK_EQ_U64(test, known_at(&cause, LATER + month_ms + 1u), 0);
    CHECK_EQ_U64(test, enter(3, &cause).rc, ITEMBOOK_APPLIED);
    itembook_kit_close_at(3, LATER);
    CHECK_EQ_U64(test, known_at(&cause, LATER + month_ms), 3);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), 1);
}

static void t_an_item_without_a_cause_leaves_none(ctest_t *test) {
    itembook_cause none = {.project = PROJECT, .kind = SORT};
    g_book = itembook_kit_begin(KIT_FEW);
    CHECK_EQ_U64(test, enter(1, &none).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, enter(2, &none).rc, ITEMBOOK_APPLIED);
    CHECK_EQ_U64(test, known_at(&none, KIT_TIME), 0);
    itembook_kit_close(1);
    CHECK_EQ_U64(test, known_at(&none, KIT_TIME), 0);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), 0);
}

static void end_number(uint64_t number, uint64_t time_ms) {
    itembook_cause cause = {.number = number};
    enter_and_close(number, &cause, time_ms);
    itembook_sweep(g_book, UINT64_MAX);
}

static uint64_t known_number(uint64_t number) {
    itembook_cause cause = {.number = number};
    return known_at(&cause, KIT_TIME);
}

static uint32_t fill_table(void) {
    uint32_t known = 0;
    g_book = itembook_kit_begin(1);
    for (uint64_t number = 1; number <= ITEMBOOK_ENDED_MOST; number++) end_number(number, KIT_TIME + number * STEP);
    for (uint64_t number = 1; number <= ITEMBOOK_ENDED_MOST; number++) known += known_number(number) == number ? 1u : 0u;
    return known;
}

static void only_the_second_is_gone(ctest_t *test) {
    CHECK_EQ_U64(test, known_number(1), 1);
    CHECK_EQ_U64(test, known_number(2), 0);
    CHECK_EQ_U64(test, known_number(3), 3);
}

static void t_a_full_table_forgets_the_oldest(ctest_t *test) {
    CHECK_EQ_U64(test, fill_table(), ITEMBOOK_ENDED_MOST);
    end_number(1, KIT_TIME + (ITEMBOOK_ENDED_MOST + 1) * STEP);
    CHECK_EQ_U64(test, known_number(2), 2);
    end_number(ITEMBOOK_ENDED_MOST + 1, KIT_TIME + 3 * STEP + EARLY);
    only_the_second_is_gone(test);
    end_number(ITEMBOOK_ENDED_MOST + 2, KIT_TIME + ITEMBOOK_ENDED_MOST * STEP);
    CHECK(test, known_number(3) == 0 && known_number(ITEMBOOK_ENDED_MOST + 1) != 0);
    end_number(ITEMBOOK_ENDED_MOST + 3, KIT_TIME + ITEMBOOK_ENDED_MOST * STEP);
    CHECK(test, known_number(ITEMBOOK_ENDED_MOST + 1) == 0 && known_number(4) == 4);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), ITEMBOOK_ENDED_MOST);
}

static void t_a_full_table_does_not_take_a_late_older_one(ctest_t *test) {
    CHECK_EQ_U64(test, fill_table(), ITEMBOOK_ENDED_MOST);
    end_number(ITEMBOOK_ENDED_MOST + 1, KIT_TIME + STEP - 1);
    CHECK_EQ_U64(test, known_number(ITEMBOOK_ENDED_MOST + 1), 0);
    CHECK_EQ_U64(test, known_number(1), 1);
    CHECK_EQ_U64(test, itembook_kit_state_ended(), ITEMBOOK_ENDED_MOST);
    end_number(ITEMBOOK_ENDED_MOST + 2, KIT_TIME + STEP);
    CHECK_EQ_U64(test, known_number(ITEMBOOK_ENDED_MOST + 2), ITEMBOOK_ENDED_MOST + 2);
    CHECK_EQ_U64(test, known_number(1), 0);
}

static void t_of_two_at_the_same_time_the_first_goes_first(ctest_t *test) {
    g_book = itembook_kit_begin(1);
    for (uint64_t number = 1; number <= ITEMBOOK_ENDED_MOST + 2; number++) end_number(number, KIT_TIME);
    CHECK(test, known_number(1) == 0 && known_number(2) == 0 && known_number(3) == 3);
    CHECK_EQ_U64(test, known_number(ITEMBOOK_ENDED_MOST + 1), ITEMBOOK_ENDED_MOST + 1);
}

static void t_a_place_used_again_leaves_its_old_bucket(ctest_t *test) {
    uint64_t second = next_in_bucket(FAR_NUMBER);
    g_book = itembook_kit_begin(1);
    end_number(FAR_NUMBER, LATER);
    end_number(second, KIT_TIME);
    for (uint64_t number = 1; number < ITEMBOOK_ENDED_MOST; number++) end_number(number, LATER);
    CHECK_EQ_U64(test, known_number(second), 0);
    CHECK_EQ_U64(test, known_number(FAR_NUMBER), FAR_NUMBER);
    CHECK_EQ_U64(test, known_number(ITEMBOOK_ENDED_MOST - 1), ITEMBOOK_ENDED_MOST - 1);
}

CTEST_SUITE("itembook_cause",
            {"the_same_number_in_two_projects_is_two_causes", t_the_same_number_in_two_projects_is_two_causes},
            {"the_same_number_of_two_kinds_is_two_causes", t_the_same_number_of_two_kinds_is_two_causes},
            {"two_numbers_in_one_bucket_are_two_causes", t_two_numbers_in_one_bucket_are_two_causes},
            {"a_cause_is_known_for_30_days_and_not_longer", t_a_cause_is_known_for_30_days_and_not_longer},
            {"a_known_cause_says_how_it_ended", t_a_known_cause_says_how_it_ended},
            {"the_open_item_and_then_the_last_close_count", t_the_open_item_and_then_the_last_close_count},
            {"a_late_older_close_does_not_shorten_the_30_days", t_a_late_older_close_does_not_shorten_the_30_days},
            {"an_item_without_a_cause_leaves_none", t_an_item_without_a_cause_leaves_none},
            {"a_full_table_forgets_the_oldest", t_a_full_table_forgets_the_oldest},
            {"a_full_table_does_not_take_a_late_older_one", t_a_full_table_does_not_take_a_late_older_one},
            {"of_two_at_the_same_time_the_first_goes_first", t_of_two_at_the_same_time_the_first_goes_first},
            {"a_place_used_again_leaves_its_old_bucket", t_a_place_used_again_leaves_its_old_bucket})
