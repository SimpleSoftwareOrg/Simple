#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/editorial/yes_rows/yes_rows.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { YES_SHEET_TEST_PERSON = 44, YES_SHEET_TEST_ROW_BYTES = 512 };

static const int64_t YES_SHEET_TEST_MOMENT = 1800000000123456LL;
static posting_view_bench yes_sheet_test_bench;

typedef struct yes_sheet_test_case {
    int64_t yes_us;
    uint32_t yes_person;
    uint8_t state;
    uint8_t approve_again;
    uint8_t reserved[2];
    const char *yes;
    const char *why;
} yes_sheet_test_case;

static void yes_sheet_test_seed(const yes_sheet_test_case *item) {
    const bool is_active = item->state == EDITORIAL_POST_APPROVED_STATE || item->state == EDITORIAL_POST_SCHEDULED_STATE;
    posts_entry *entry;
    posting_content_post *held;
    if (!posting_view_show_kit_open(&yes_sheet_test_bench)) return;
    posting_view_show_kit_seed(is_active ? SHOW_KIT_APPROVED_PLANNED : SHOW_KIT_DRAFT_READY);
    entry = &posting_view_bench_posts()->entries[0];
    entry->state = item->state;
    entry->yes_person = item->yes_person;
    entry->yes_us = item->yes_us;
    if (item->approve_again == 0u) return;
    held = &posting_view_bench_content()->posts[0];
    held->state = EDITORIAL_POST_STALE_STATE;
    held->lost_why = POSTING_APPROVAL_SETUP_CHANGED;
}

static bool yes_sheet_test_collect(const yes_sheet_test_case *item, unsigned char *place, uint32_t *bytes, bool hides_person) {
    const yes_rows_ask ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(),
                               .post_id = posting_view_bench_posts()->entries[0].post_id, .hides_person = hides_person};
    yes_sheet_test_seed(item);
    return yes_sheet_collect(&ask, place, YES_SHEET_TEST_ROW_BYTES, bytes);
}

static bool yes_sheet_test_cell(const unsigned char *place, uint32_t bytes, const char *name, const char *wanted) {
    rows_data data;
    rows_place row = {0};
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text;
    if (!rows_data_open(&data, place, bytes, &yes_sheet_table) || !rows_data_next(&data, &row)) return false;
    text = rows_data_text(&data, row, core_str_from_cstr(name), digits);
    if (wanted == NULL) return text.ptr == NULL;
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static void yes_sheet_test_rows_fill(rows *builder, const void *subject) {
    yes_rows_put(builder, subject);
}

static void yes_sheet_test_one_row(ctest_t *test, const yes_sheet_test_case *item) {
    static unsigned char sheet_place[YES_SHEET_TEST_ROW_BYTES];
    static unsigned char rows_place[YES_SHEET_TEST_ROW_BYTES];
    uint32_t sheet_bytes = 0u;
    uint32_t rows_bytes = 0u;
    yes_sheet_test_seed(item);
    const yes_rows_ask rows_ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(),
                                   .post_id = posting_view_bench_posts()->entries[0].post_id};
    const rows_reply reply = {.fill = yes_sheet_test_rows_fill, .subject = &rows_ask};
    const yes_rows_ask sheet_ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(),
                                     .post_id = posting_view_bench_posts()->entries[0].post_id};
    CHECK(test, rows_collect(&reply, rows_place, sizeof rows_place, &rows_bytes));
    CHECK(test, yes_sheet_collect(&sheet_ask, sheet_place, sizeof sheet_place, &sheet_bytes));
    CHECK(test, rows_bytes > 0u && sheet_bytes == rows_bytes);
    CHECK(test, memcmp(rows_place, sheet_place, rows_bytes) == 0);
    CHECK(test, yes_sheet_test_cell(sheet_place, sheet_bytes, "id", "approval"));
    CHECK(test, yes_sheet_test_cell(sheet_place, sheet_bytes, "yes", item->yes));
    CHECK(test, yes_sheet_test_cell(sheet_place, sheet_bytes, "why", item->why));
}

static void t_the_row_is_that_of_yes_rows(ctest_t *test) {
    static const yes_sheet_test_case cases[] = {
        {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = YES_SHEET_TEST_PERSON, .state = EDITORIAL_POST_SCHEDULED_STATE,
         .yes = "counts"},
        {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = YES_SHEET_TEST_PERSON, .state = EDITORIAL_POST_REJECTED_STATE,
         .yes = "ended", .why = "rejected"},
        {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = 0u, .state = EDITORIAL_POST_DRAFT, .yes = "none"}
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) yes_sheet_test_one_row(test, &cases[index]);
}

static void t_a_post_that_is_not_there_has_no_row(ctest_t *test) {
    static unsigned char place[YES_SHEET_TEST_ROW_BYTES];
    uint32_t bytes = 99u;
    const uint8_t missing[EDITORIAL_ID_BYTES] = {0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
                                                 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu};
    CHECK(test, posting_view_show_kit_open(&yes_sheet_test_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    const yes_rows_ask ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(), .post_id = missing};
    CHECK(test, yes_sheet_collect(&ask, place, sizeof place, &bytes));
    CHECK_EQ_U64(test, bytes, 0u);
    CHECK(test, yes_sheet_test_cell(place, bytes, "yes", NULL) == false);
    CHECK_EQ_U64(test, yes_rows_person_of(ask.posts, missing), 0u);
    CHECK(test, yes_rows_person_of(NULL, missing) == 0u && yes_rows_person_of(ask.posts, NULL) == 0u);
}

static void t_the_look_only_login_gets_no_number(ctest_t *test) {
    static unsigned char place[YES_SHEET_TEST_ROW_BYTES];
    uint32_t bytes = 0u;
    const yes_sheet_test_case item = {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = YES_SHEET_TEST_PERSON,
                                      .state = EDITORIAL_POST_SCHEDULED_STATE};
    CHECK(test, yes_sheet_test_collect(&item, place, &bytes, true));
    CHECK(test, yes_sheet_test_cell(place, bytes, "yes", "counts"));
    CHECK(test, yes_sheet_test_cell(place, bytes, "yes_at", "1800000000"));
    CHECK(test, yes_sheet_test_cell(place, bytes, "person", NULL) && yes_sheet_test_cell(place, bytes, "person_gone", NULL));
}

static core_str_t yes_sheet_test_name(const char *people) {
    const uint32_t person = yes_rows_person_of(posting_view_bench_posts(), posting_view_bench_posts()->entries[0].post_id);
    return person == YES_SHEET_TEST_PERSON && people != NULL ? core_str_from_cstr(people) : (core_str_t){0};
}

static void yes_sheet_test_person(ctest_t *test, const char *people, const char *person, const char *gone) {
    static unsigned char place[YES_SHEET_TEST_ROW_BYTES];
    uint32_t bytes = 0u;
    const yes_sheet_test_case item = {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = YES_SHEET_TEST_PERSON,
                                      .state = EDITORIAL_POST_SCHEDULED_STATE};
    yes_sheet_test_seed(&item);
    const yes_rows_ask ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(),
                              .post_id = posting_view_bench_posts()->entries[0].post_id, .person_name = yes_sheet_test_name(people)};
    CHECK(test, yes_sheet_collect(&ask, place, sizeof place, &bytes));
    CHECK(test, yes_sheet_test_cell(place, bytes, "person", person) && yes_sheet_test_cell(place, bytes, "person_gone", gone));
}

static uint32_t yes_sheet_test_seen(uint32_t person, const char *people, bool hides_person, unsigned char *place) {
    uint32_t bytes = 0u;
    const yes_sheet_test_case item = {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = person, .state = EDITORIAL_POST_SCHEDULED_STATE};
    yes_sheet_test_seed(&item);
    const yes_rows_ask ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(),
                              .post_id = posting_view_bench_posts()->entries[0].post_id, .person_name = yes_sheet_test_name(people),
                              .hides_person = hides_person};
    return yes_sheet_collect(&ask, place, YES_SHEET_TEST_ROW_BYTES, &bytes) ? bytes : 0u;
}

static void t_the_look_only_login_cannot_tell_who_approved(ctest_t *test) {
    static unsigned char named[YES_SHEET_TEST_ROW_BYTES];
    static unsigned char gone[YES_SHEET_TEST_ROW_BYTES];
    static unsigned char other[YES_SHEET_TEST_ROW_BYTES];
    const uint32_t bytes = yes_sheet_test_seen(YES_SHEET_TEST_PERSON, "Lena Example", true, named);
    CHECK(test, bytes > 0u && yes_sheet_test_seen(YES_SHEET_TEST_PERSON, NULL, true, gone) == bytes && memcmp(named, gone, bytes) == 0);
    CHECK(test, yes_sheet_test_seen(YES_SHEET_TEST_PERSON + 1u, "Lena Example", true, other) == bytes && memcmp(named, other, bytes) == 0);
    CHECK(test, yes_sheet_test_seen(YES_SHEET_TEST_PERSON, "Lena Example", false, named) != yes_sheet_test_seen(YES_SHEET_TEST_PERSON, NULL, false, gone));
}

static void t_the_person_has_a_name_or_is_gone(ctest_t *test) {
    yes_sheet_test_person(test, "Lena Example", "Lena Example", "0");
    yes_sheet_test_person(test, NULL, NULL, "1");
}

static void t_the_table_holds_facts(ctest_t *test) {
    CHECK(test, rows_table_sound(&yes_sheet_table) && rows_table_facts(&yes_sheet_table));
    CHECK(test, rows_table_ids(&yes_sheet_table, yes_sheet_table.shape));
}

static void t_every_reason_is_a_state(ctest_t *test) {
    const rows_field *why = rows_table_column(&yes_sheet_table, yes_sheet_table.shape, core_str_from_cstr("why"));
    const uint8_t states[] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE,
                              EDITORIAL_POST_APPROVED_STATE};
    CHECK(test, why != NULL && rows_state_known(why, core_str_from_cstr("earlier_online")));
    for (uint32_t number = 0u; why != NULL && number <= UINT8_MAX; number++) {
        for (size_t index = 0u; index < sizeof states; index++) {
            const yes_rows_facts facts = {.yes_person = 1u, .state = states[index], .reason = number & UINT8_MAX,
                                          .approval_why = number & UINT8_MAX, .approve_again = 1u};
            CHECK(test, rows_state_known(why, core_str_from_cstr(yes_rows_decide(&facts).why)));
        }
    }
}

static void t_a_place_without_room_gives_no_half_row(ctest_t *test) {
    static unsigned char place[YES_SHEET_TEST_ROW_BYTES];
    const yes_sheet_test_case item = {.yes_us = YES_SHEET_TEST_MOMENT, .yes_person = YES_SHEET_TEST_PERSON,
                                      .state = EDITORIAL_POST_SCHEDULED_STATE};
    uint32_t whole = 0u;
    CHECK(test, yes_sheet_test_collect(&item, place, &whole, false));
    const yes_rows_ask ask = {.posts = posting_view_bench_posts(), .content = posting_view_bench_content(),
                               .post_id = posting_view_bench_posts()->entries[0].post_id};
    for (uint32_t capacity = 0u; capacity < whole; capacity++) {
        uint32_t bytes = 7u;
        CHECK(test, !yes_sheet_collect(&ask, place, capacity, &bytes));
        CHECK_EQ_U64(test, bytes, 0u);
    }
}

CTEST_SUITE("yes_sheet", {"the_row_is_that_of_yes_rows", t_the_row_is_that_of_yes_rows},
            {"a_post_that_is_not_there_has_no_row", t_a_post_that_is_not_there_has_no_row},
            {"the_look_only_login_gets_no_number", t_the_look_only_login_gets_no_number},
            {"the_look_only_login_cannot_tell_who_approved", t_the_look_only_login_cannot_tell_who_approved},
            {"the_person_has_a_name_or_is_gone", t_the_person_has_a_name_or_is_gone},
            {"the_table_holds_facts", t_the_table_holds_facts},
            {"every_reason_is_a_state", t_every_reason_is_a_state},
            {"a_place_without_room_gives_no_half_row", t_a_place_without_room_gives_no_half_row})
