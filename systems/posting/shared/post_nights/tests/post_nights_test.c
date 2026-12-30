#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/post_nights/post_nights.h"

typedef struct post_nights_test_fixture {
    post_nights_book book;
    uint8_t event_ids[POST_NIGHTS_MOST][POST_NIGHTS_ID_BYTES];
    int64_t end_utc[POST_NIGHTS_MOST];
    uint8_t post_id[POST_NIGHTS_ID_BYTES];
    post_nights_list list;
} post_nights_test_fixture;

static void post_nights_test_make_id(uint8_t target[POST_NIGHTS_ID_BYTES], uint8_t number) {
    for (uint32_t index = 0; index < POST_NIGHTS_ID_BYTES; index++) target[index] = number;
}

static void post_nights_test_reset(post_nights_test_fixture *fixture) {
    memset(&fixture->book, 0, sizeof fixture->book);
    memset(fixture->event_ids, 0, sizeof fixture->event_ids);
    memset(fixture->end_utc, 0, sizeof fixture->end_utc);
    memset(fixture->post_id, 0, sizeof fixture->post_id);
    fixture->list = (post_nights_list){
        .event_ids = fixture->event_ids,
        .end_utc = fixture->end_utc,
        .post_id = fixture->post_id,
        .count = 0,
    };
}

static void post_nights_test_prepare(post_nights_test_fixture *fixture, uint8_t post_number, uint8_t count, int64_t base_end) {
    post_nights_test_make_id(fixture->post_id, post_number);
    fixture->list.count = count;
    for (uint8_t number = 1; number <= count; number++) {
        post_nights_test_make_id(fixture->event_ids[number - 1], number);
        fixture->end_utc[number - 1] = base_end + number;
    }
}

static bool post_nights_test_fill(post_nights_test_fixture *fixture, uint8_t rows_count, int64_t base_end, int64_t now_utc) {
    for (uint8_t number = 1; number <= rows_count; number++) {
        post_nights_test_prepare(fixture, number, 1, base_end);
        if (!post_nights_set(&fixture->book, &fixture->list, now_utc)) return false;
    }
    return true;
}

static void post_nights_test_a_list_is_kept_and_found(ctest_t *test) {
    static post_nights_test_fixture fixture;
    uint8_t zero_id[POST_NIGHTS_ID_BYTES] = {0};
    uint8_t event_id[POST_NIGHTS_ID_BYTES];
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 2, 1000);
    CHECK_EQ_U64(test, sizeof(post_nights_row), 216);
    CHECK_EQ_U64(test, sizeof(post_nights_book), 6912);
    CHECK_EQ_U64(test, sizeof(post_nights_list), 32);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[0]);
    CHECK_EQ_U64(test, fixture.book.rows[0].count, 2);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[0], 1001);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[1], 1002);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[2], 0);
    CHECK_EQ_MEM(test, fixture.book.rows[0].post_id, 16, fixture.post_id, 16);
    CHECK(test, post_nights_same(&fixture.book, &fixture.list));
    CHECK_EQ_U64(test, post_nights_place(&fixture.book.rows[0], fixture.event_ids[0]), 0);
    CHECK_EQ_U64(test, post_nights_place(&fixture.book.rows[0], fixture.event_ids[1]), 1);
    post_nights_test_make_id(event_id, 9);
    CHECK_EQ_U64(test, post_nights_place(&fixture.book.rows[0], event_id), POST_NIGHTS_NONE);
    CHECK_EQ_I64(test, post_nights_last_end(&fixture.book.rows[0]), 1002);
    CHECK(test, !post_nights_is_over(&fixture.book.rows[0], 500));
    CHECK(test, post_nights_find(&fixture.book, zero_id) == NULL);
}

static void post_nights_test_a_new_list_replaces_the_old_one_in_its_row(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 2, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 2, 1, 1100);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[1]);
    post_nights_test_prepare(&fixture, 1, 1, 2000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[0]);
    CHECK_EQ_U64(test, fixture.book.rows[0].count, 1);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[0], 2001);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[1], 0);
    CHECK_EQ_U64(test, fixture.book.rows[0].event_ids[1][0], 0);
    CHECK_EQ_I64(test, fixture.book.rows[1].end_utc[0], 1101);
}

static void post_nights_test_an_empty_list_frees_the_row(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book empty_book;
    memset(&empty_book, 0, sizeof empty_book);
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 1, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 1, 0, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == NULL);
    CHECK(test, memcmp(&fixture.book, &empty_book, sizeof empty_book) == 0);
    post_nights_test_prepare(&fixture, 9, 0, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, memcmp(&fixture.book, &empty_book, sizeof empty_book) == 0);
}

static void post_nights_test_eight_fit_and_nine_do_not(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book before;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 8, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[0]);
    CHECK_EQ_U64(test, fixture.book.rows[0].count, 8);
    CHECK_EQ_U64(test, post_nights_place(&fixture.book.rows[0], fixture.event_ids[7]), 7);
    post_nights_test_prepare(&fixture, 2, 8, 1000);
    fixture.list.count = 9;
    before = fixture.book;
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, memcmp(&fixture.book, &before, sizeof before) == 0);
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == NULL);
}

static void post_nights_test_a_wrong_list_changes_nothing(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book before;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 2, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    before = fixture.book;
    post_nights_test_prepare(&fixture, 2, 1, 2000);
    memset(fixture.post_id, 0, sizeof fixture.post_id);
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, memcmp(&fixture.book, &before, sizeof before) == 0);
    post_nights_test_prepare(&fixture, 2, 1, 2000);
    memset(fixture.event_ids[0], 0, sizeof fixture.event_ids[0]);
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, memcmp(&fixture.book, &before, sizeof before) == 0);
    post_nights_test_prepare(&fixture, 2, 2, 2000);
    memcpy(fixture.event_ids[1], fixture.event_ids[0], POST_NIGHTS_ID_BYTES);
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, memcmp(&fixture.book, &before, sizeof before) == 0);
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == NULL);
}

static void post_nights_test_the_33rd_post_has_no_room(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book before;
    post_nights_test_reset(&fixture);
    CHECK(test, post_nights_test_fill(&fixture, 32, 10000, 500));
    before = fixture.book;
    post_nights_test_prepare(&fixture, 33, 1, 10000);
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, memcmp(&fixture.book, &before, sizeof before) == 0);
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == NULL);
    post_nights_test_prepare(&fixture, 32, 1, 10000);
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[31]);
}

static void post_nights_test_a_row_that_is_over_makes_room(ctest_t *test) {
    static post_nights_test_fixture fixture;
    uint8_t event_id[POST_NIGHTS_ID_BYTES];
    post_nights_test_reset(&fixture);
    CHECK(test, post_nights_test_fill(&fixture, 32, 10000, 500));
    post_nights_test_prepare(&fixture, 1, 1, 100);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 33, 1, 20000);
    post_nights_test_make_id(fixture.event_ids[0], 9);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[0]);
    CHECK_EQ_U64(test, fixture.book.rows[0].count, 1);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[0], 20001);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[1], 0);
    post_nights_test_make_id(event_id, 1);
    CHECK_EQ_U64(test, post_nights_place(&fixture.book.rows[0], event_id), POST_NIGHTS_NONE);
    CHECK_EQ_U64(test, post_nights_place(&fixture.book.rows[0], fixture.event_ids[0]), 0);
    post_nights_test_prepare(&fixture, 1, 1, 100);
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == NULL);
}

static void post_nights_test_one_night_that_is_not_over_keeps_the_row(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book before;
    post_nights_test_reset(&fixture);
    CHECK(test, post_nights_test_fill(&fixture, 32, 10000, 500));
    post_nights_test_prepare(&fixture, 1, 2, 100);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    before = fixture.book;
    post_nights_test_prepare(&fixture, 33, 1, 20000);
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 102));
    CHECK(test, memcmp(&fixture.book, &before, sizeof before) == 0);
    post_nights_test_prepare(&fixture, 1, 2, 100);
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[0]);
}

static void post_nights_test_equal_is_not_over(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 2, 100);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, !post_nights_is_over(&fixture.book.rows[0], 102));
    CHECK(test, post_nights_is_over(&fixture.book.rows[0], 103));
    CHECK(test, post_nights_is_over(NULL, 102));
    post_nights_test_prepare(&fixture, 1, 2, 100);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 102));
    CHECK(test, !post_nights_is_over(&fixture.book.rows[0], 102));
    CHECK_EQ_I64(test, post_nights_last_end(&fixture.book.rows[0]), 102);
    CHECK_EQ_I64(test, post_nights_last_end(&fixture.book.rows[1]), 0);
}

static void post_nights_test_a_moved_night_moves_its_end_in_every_row(ctest_t *test) {
    static post_nights_test_fixture fixture;
    uint8_t event_one[POST_NIGHTS_ID_BYTES];
    uint8_t event_four[POST_NIGHTS_ID_BYTES];
    uint8_t event_five[POST_NIGHTS_ID_BYTES];
    post_nights_test_reset(&fixture);
    post_nights_test_make_id(event_one, 1);
    post_nights_test_make_id(event_four, 4);
    post_nights_test_make_id(event_five, 5);
    post_nights_test_prepare(&fixture, 1, 2, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 2, 2, 2000);
    post_nights_test_make_id(fixture.event_ids[0], 3);
    post_nights_test_make_id(fixture.event_ids[1], 1);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 3, 1, 3000);
    post_nights_test_make_id(fixture.event_ids[0], 4);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_event_end(&fixture.book, event_one, 7777);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[0], 7777);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[1], 1002);
    CHECK_EQ_I64(test, fixture.book.rows[1].end_utc[0], 2001);
    CHECK_EQ_I64(test, fixture.book.rows[1].end_utc[1], 7777);
    CHECK_EQ_I64(test, fixture.book.rows[2].end_utc[0], 3001);
    post_nights_event_end(&fixture.book, event_four, 8888);
    CHECK_EQ_I64(test, fixture.book.rows[2].end_utc[0], 8888);
    post_nights_event_end(&fixture.book, event_five, 9999);
    CHECK_EQ_I64(test, fixture.book.rows[0].end_utc[0], 7777);
}

static void post_nights_test_the_same_list_in_another_order_is_another_list(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 2, 1000);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_same(&fixture.book, &fixture.list));
    fixture.end_utc[0] = 99;
    fixture.end_utc[1] = 88;
    CHECK(test, post_nights_same(&fixture.book, &fixture.list));
    memcpy(fixture.event_ids[0], fixture.event_ids[1], POST_NIGHTS_ID_BYTES);
    post_nights_test_make_id(fixture.event_ids[1], 1);
    CHECK(test, !post_nights_same(&fixture.book, &fixture.list));
    fixture.list.count = 0;
    CHECK(test, !post_nights_same(&fixture.book, &fixture.list));
    post_nights_test_prepare(&fixture, 9, 0, 1000);
    CHECK(test, post_nights_same(&fixture.book, &fixture.list));
}

static void post_nights_test_has_room_empty(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 1, 1000);
    CHECK(test, post_nights_has_room(&fixture.book, fixture.post_id, 500));
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
}

static void post_nights_test_has_room_31(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    CHECK(test, post_nights_test_fill(&fixture, 31, 10000, 500));
    post_nights_test_prepare(&fixture, 32, 1, 10000);
    CHECK(test, post_nights_has_room(&fixture.book, fixture.post_id, 500));
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
}

static void post_nights_test_has_room_32(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    CHECK(test, post_nights_test_fill(&fixture, 32, 10000, 500));
    post_nights_test_prepare(&fixture, 33, 1, 10000);
    CHECK(test, !post_nights_has_room(&fixture.book, fixture.post_id, 500));
    CHECK(test, !post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 1, 1, 100);
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    post_nights_test_prepare(&fixture, 33, 1, 20000);
    CHECK(test, post_nights_has_room(&fixture.book, fixture.post_id, 500));
    CHECK(test, post_nights_set(&fixture.book, &fixture.list, 500));
    CHECK(test, post_nights_find(&fixture.book, fixture.post_id) == &fixture.book.rows[0]);
}

static void post_nights_test_has_room_says_what_set_does(ctest_t *test) {
    post_nights_test_has_room_empty(test);
    post_nights_test_has_room_31(test);
    post_nights_test_has_room_32(test);
}

static void post_nights_test_null_book_functions(ctest_t *test) {
    static post_nights_test_fixture fixture;
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 1, 1000);
    CHECK(test, !post_nights_set(NULL, &fixture.list, 0));
    CHECK(test, !post_nights_set(&fixture.book, NULL, 0));
    CHECK(test, post_nights_find(NULL, fixture.post_id) == NULL);
    CHECK(test, post_nights_find(&fixture.book, NULL) == NULL);
    CHECK(test, !post_nights_has_room(NULL, fixture.post_id, 0));
    CHECK(test, !post_nights_has_room(&fixture.book, NULL, 0));
    CHECK(test, !post_nights_same(NULL, &fixture.list));
    CHECK(test, !post_nights_same(&fixture.book, NULL));
}

static void post_nights_test_null_row_functions(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book empty_book;
    memset(&empty_book, 0, sizeof empty_book);
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 1, 1000);
    CHECK(test, post_nights_place(NULL, fixture.event_ids[0]) == POST_NIGHTS_NONE);
    CHECK(test, post_nights_place(&fixture.book.rows[0], NULL) == POST_NIGHTS_NONE);
    CHECK(test, post_nights_is_over(NULL, 0));
    CHECK_EQ_I64(test, post_nights_last_end(NULL), 0);
    post_nights_event_end(NULL, fixture.event_ids[0], 100);
    post_nights_event_end(&fixture.book, NULL, 100);
    CHECK(test, memcmp(&fixture.book, &empty_book, sizeof empty_book) == 0);
}

static void post_nights_test_null_list_fields(ctest_t *test) {
    static post_nights_test_fixture fixture;
    static post_nights_book empty_book;
    post_nights_list broken = {0};
    memset(&empty_book, 0, sizeof empty_book);
    post_nights_test_reset(&fixture);
    post_nights_test_prepare(&fixture, 1, 1, 1000);
    CHECK(test, !post_nights_set(&fixture.book, &broken, 0));
    broken.post_id = fixture.post_id;
    broken.count = 1;
    CHECK(test, !post_nights_set(&fixture.book, &broken, 0));
    CHECK(test, !post_nights_same(&fixture.book, &broken));
    CHECK(test, memcmp(&fixture.book, &empty_book, sizeof empty_book) == 0);
}

static void post_nights_test_null_is_harmless(ctest_t *test) {
    post_nights_test_null_book_functions(test);
    post_nights_test_null_row_functions(test);
    post_nights_test_null_list_fields(test);
}

CTEST_SUITE("post_nights",
            {"a_list_is_kept_and_found", post_nights_test_a_list_is_kept_and_found},
            {"a_new_list_replaces_the_old_one_in_its_row", post_nights_test_a_new_list_replaces_the_old_one_in_its_row},
            {"an_empty_list_frees_the_row", post_nights_test_an_empty_list_frees_the_row},
            {"eight_fit_and_nine_do_not", post_nights_test_eight_fit_and_nine_do_not},
            {"a_wrong_list_changes_nothing", post_nights_test_a_wrong_list_changes_nothing},
            {"the_33rd_post_has_no_room", post_nights_test_the_33rd_post_has_no_room},
            {"a_row_that_is_over_makes_room", post_nights_test_a_row_that_is_over_makes_room},
            {"one_night_that_is_not_over_keeps_the_row", post_nights_test_one_night_that_is_not_over_keeps_the_row},
            {"equal_is_not_over", post_nights_test_equal_is_not_over},
            {"a_moved_night_moves_its_end_in_every_row", post_nights_test_a_moved_night_moves_its_end_in_every_row},
            {"the_same_list_in_another_order_is_another_list", post_nights_test_the_same_list_in_another_order_is_another_list},
            {"has_room_says_what_set_does", post_nights_test_has_room_says_what_set_does},
            {"null_is_harmless", post_nights_test_null_is_harmless})
