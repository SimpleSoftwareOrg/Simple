#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

static posting_pictures_book pictures_book;
static posting_pictures_book pictures_before;
static pictures_kit_list pictures_list;

static core_str_t pictures_str(const char *text) {
    return (core_str_t){.ptr = text, .len = strlen(text)};
}

static posting_pictures_why pictures_put(const posting_pictures_held *held) {
    posting_pictures_change change = pictures_kit_change(&pictures_list);
    return posting_pictures_set(&pictures_book, &change, held);
}

static posting_pictures_why pictures_put_one(uint32_t number, const char *address, const posting_pictures_held *held) {
    pictures_kit_one(&pictures_list, number, address);
    return pictures_put(held);
}

static bool pictures_has(uint32_t number) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, number, false);
    return posting_pictures_find(&pictures_book, event_id) < 128;
}

static void pictures_mark(uint32_t number, bool closed, posting_pictures_held *held) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, number, false);
    posting_pictures_hold(&pictures_book, event_id, closed, held);
}

static void pictures_fill(void) {
    posting_pictures_held held = {{0}};
    memset(&pictures_book, 0, sizeof pictures_book);
    for (uint32_t number = 1; number <= 128; number++) (void)pictures_put_one(number, "https://media.example.test/a.jpg", &held);
}

static void t_pictures_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_PICTURES_ROWS, 128);
    CHECK_EQ_U64(test, POSTING_PICTURES_PER_POST, 4);
    CHECK_EQ_U64(test, sizeof(posting_pictures_row), 1216);
    CHECK_EQ_U64(test, sizeof(posting_pictures_book), 155656);
    CHECK_EQ_U64(test, CALENDAR_IMAGES_MAX, 16);
    CHECK_EQ_U64(test, CALENDAR_IMAGE_URL_MAX, 256);
    CHECK_EQ_U64(test, CALENDAR_IMAGE_VARIANT_MAX, 32);
}

static void t_pictures_every_case_of_the_table(ctest_t *test) {
    for (size_t index = 0; index < PICTURES_KIT_CASES; index++) {
        const pictures_kit_case *item = &PICTURES_KIT_TABLE[index];
        posting_pictures_change change;
        pictures_kit_case_list(item, false, &pictures_list);
        change = pictures_kit_change(&pictures_list);
        CHECK_EQ_U64(test, posting_pictures_post_list_check(&change), item->post_why);
        pictures_kit_case_list(item, true, &pictures_list);
        change = pictures_kit_change(&pictures_list);
        CHECK_EQ_U64(test, posting_pictures_event_list_valid(&change), item->event_ok);
    }
}

static void t_pictures_an_event_of_the_calendar_is_refused(ctest_t *test) {
    posting_pictures_change change;
    pictures_kit_case_list(&PICTURES_KIT_TABLE[0], true, &pictures_list);
    change = pictures_kit_change(&pictures_list);
    CHECK_EQ_U64(test, posting_pictures_post_list_check(&change), POSTING_PICTURES_HAS_EVENT);
}

static void t_pictures_address_of_256_and_257_bytes(ctest_t *test) {
    static const posting_pictures_held held;
    static char address[258];
    memset(address, 'a', sizeof address);
    memcpy(address, "https://", 8);
    address[256] = '\0';
    memset(&pictures_book, 0, sizeof pictures_book);
    CHECK_EQ_U64(test, pictures_put_one(1, address, &held), POSTING_PICTURES_OK);
    CHECK_EQ_U64(test, pictures_book.rows[0].images[0].url_len, 256);
    CHECK_EQ_MEM(test, pictures_book.rows[0].images[0].url, 256, address, 256);
    address[256] = 'a';
    address[257] = '\0';
    CHECK_EQ_U64(test, pictures_put_one(1, address, &held), POSTING_PICTURES_BAD_ADDRESS);
    CHECK(test, !posting_pictures_address_valid(pictures_str(address), 256));
}

static bool pictures_under(const char *base, const char *address) {
    return posting_pictures_under_base(pictures_str(base), pictures_str(address));
}

static void t_pictures_base_matches_at_a_slash_only(ctest_t *test) {
    CHECK(test, pictures_under("https://media.example.test/p", "https://media.example.test/p/a.jpg"));
    CHECK(test, pictures_under("https://media.example.test/p", "https://media.example.test/p"));
    CHECK(test, pictures_under("https://media.example.test/", "https://media.example.test/a.jpg"));
    CHECK(test, !pictures_under("https://media.example.test/p", "https://media.example.test/pa.jpg"));
    CHECK(test, !pictures_under("https://media.example.test/p", "https://media.example.test/"));
    CHECK(test, !pictures_under("https://media.example.test/p", "https://media.example.invalid/p/a.jpg"));
    CHECK(test, !pictures_under("https://media.example.test/p", "https://MEDIA.example.test/p/a.jpg"));
    CHECK(test, !pictures_under("https://media.example.test", "https://media.example.test.other.invalid/a.jpg"));
}

static void t_pictures_no_base_matches_nothing(ctest_t *test) {
    CHECK(test, !pictures_under("", "https://media.example.test/a.jpg"));
    CHECK(test, !posting_pictures_under_base((core_str_t){NULL, 0}, pictures_str("https://media.example.test/a.jpg")));
}

static bool pictures_list_under(const char *base) {
    posting_pictures_change change = pictures_kit_change(&pictures_list);
    return posting_pictures_change_under_base(&change, pictures_str(base));
}

static void t_pictures_one_row_outside_the_base_fails_the_list(ctest_t *test) {
    pictures_kit_one(&pictures_list, 1, "https://media.example.test/a.jpg");
    CHECK(test, pictures_list_under("https://media.example.test/"));
    pictures_kit_add(&pictures_list, "wide", "https://other.example.test/a.jpg");
    CHECK(test, !pictures_list_under("https://media.example.test/"));
}

static void t_pictures_set_replace_and_remove(ctest_t *test) {
    posting_pictures_held held = {{0}};
    memset(&pictures_book, 0, sizeof pictures_book);
    CHECK_EQ_U64(test, pictures_put_one(1, "https://media.example.test/a.jpg", &held), POSTING_PICTURES_OK);
    CHECK_EQ_U64(test, pictures_put_one(1, "https://media.example.test/longer.jpg", &held), POSTING_PICTURES_OK);
    CHECK_EQ_U64(test, pictures_put_one(1, "https://media.example.test/b.jpg", &held), POSTING_PICTURES_OK);
    CHECK_EQ_U64(test, pictures_book.rows[1].used, 0);
    CHECK_EQ_U64(test, pictures_book.rows[0].images[0].url_len, 32);
    CHECK_EQ_U64(test, pictures_book.rows[0].images[0].url[32], 0);
    CHECK_EQ_MEM(test, pictures_book.rows[0].images[0].url, 32, "https://media.example.test/b.jpg", 32);
    pictures_kit_start(&pictures_list, pictures_book.rows[0].event_id);
    CHECK_EQ_U64(test, pictures_put(&held), POSTING_PICTURES_OK);
    CHECK(test, !pictures_has(1));
    CHECK_EQ_U64(test, pictures_put(&held), POSTING_PICTURES_OK);
}

static void t_pictures_a_refused_list_changes_nothing(ctest_t *test) {
    posting_pictures_held held = {{0}};
    memset(&pictures_book, 0, sizeof pictures_book);
    (void)pictures_put_one(1, "https://media.example.test/a.jpg", &held);
    pictures_before = pictures_book;
    for (size_t index = 0; index < PICTURES_KIT_CASES; index++) {
        if (PICTURES_KIT_TABLE[index].post_why == POSTING_PICTURES_OK) continue;
        pictures_kit_case_list(&PICTURES_KIT_TABLE[index], false, &pictures_list);
        CHECK_EQ_U64(test, pictures_put(&held), PICTURES_KIT_TABLE[index].post_why);
        CHECK_EQ_I64(test, memcmp(&pictures_book, &pictures_before, sizeof pictures_book), 0);
    }
}

static void t_pictures_full_book_never_gives_up_an_open_row(ctest_t *test) {
    posting_pictures_held held = {{0}};
    pictures_fill();
    for (uint32_t number = 1; number <= 128; number++) pictures_mark(number, false, &held);
    pictures_before = pictures_book;
    CHECK_EQ_U64(test, pictures_put_one(129, "https://media.example.test/a.jpg", &held), POSTING_PICTURES_FULL);
    CHECK_EQ_I64(test, memcmp(&pictures_book, &pictures_before, sizeof pictures_book), 0);
    CHECK_EQ_U64(test, pictures_put_one(128, "https://media.example.test/b.jpg", &held), POSTING_PICTURES_OK);
    pictures_kit_start(&pictures_list, pictures_book.rows[4].event_id);
    CHECK_EQ_U64(test, pictures_put(&held), POSTING_PICTURES_OK);
    CHECK_EQ_U64(test, pictures_put_one(129, "https://media.example.test/a.jpg", &held), POSTING_PICTURES_OK);
    CHECK(test, pictures_has(129) && !pictures_has(5));
}

static void t_pictures_closed_goes_before_unknown_and_oldest_first(ctest_t *test) {
    posting_pictures_held held = {{0}};
    pictures_fill();
    pictures_mark(1, false, &held);
    pictures_mark(1, true, &held);
    pictures_mark(90, true, &held);
    pictures_mark(70, true, &held);
    CHECK_EQ_U64(test, pictures_put_one(129, "https://media.example.test/a.jpg", &held), POSTING_PICTURES_OK);
    CHECK(test, !pictures_has(70) && pictures_has(90) && pictures_has(1));
    memset(&held, 0, sizeof held);
    pictures_mark(1, true, &held);
    pictures_mark(1, false, &held);
    CHECK_EQ_U64(test, pictures_put_one(130, "https://media.example.test/a.jpg", &held), POSTING_PICTURES_OK);
    CHECK(test, pictures_has(1) && !pictures_has(2) && pictures_has(3));
}

static void t_pictures_two_equal_names_lowest_order_wins(ctest_t *test) {
    posting_pictures_held held = {{0}};
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    char images[EDITORIAL_IMAGES_BYTES] = "square";
    memset(&pictures_book, 0, sizeof pictures_book);
    pictures_kit_one(&pictures_list, 1, "https://media.example.test/first.jpg");
    pictures_kit_add(&pictures_list, "square", "https://media.example.test/second.jpg");
    CHECK_EQ_U64(test, pictures_put(&held), POSTING_PICTURES_OK);
    memcpy(images + 32, "wide", 4);
    posting_pictures_addresses(posting_pictures_of(&pictures_book, pictures_book.rows[0].event_id), images, 2, urls);
    CHECK_EQ_MEM(test, urls[0].ptr, urls[0].len, "https://media.example.test/first.jpg", 36);
    CHECK_EQ_U64(test, urls[1].len, 0);
    CHECK_EQ_U64(test, urls[2].len, 0);
    CHECK_EQ_U64(test, urls[3].len, 0);
}

static bool pictures_changes(uint8_t name_count) {
    static const char names[EDITORIAL_IMAGES_BYTES] = "square";
    posting_pictures_change change = pictures_kit_change(&pictures_list);
    return posting_pictures_would_change(posting_pictures_of(&pictures_book, change.event_id), names, name_count, &change);
}

static void t_pictures_would_change_looks_at_used_names_only(ctest_t *test) {
    posting_pictures_held held = {{0}};
    memset(&pictures_book, 0, sizeof pictures_book);
    pictures_kit_one(&pictures_list, 1, "https://media.example.test/a.jpg");
    CHECK(test, pictures_changes(1));
    CHECK_EQ_U64(test, pictures_put(&held), POSTING_PICTURES_OK);
    CHECK(test, !pictures_changes(1));
    pictures_kit_add(&pictures_list, "square", "https://media.example.test/later.jpg");
    pictures_kit_add(&pictures_list, "wide", "https://media.example.test/wide.jpg");
    CHECK(test, !pictures_changes(1));
    pictures_kit_one(&pictures_list, 1, "https://media.example.test/b.jpg");
    CHECK(test, pictures_changes(1));
    CHECK(test, !pictures_changes(0));
    pictures_kit_start(&pictures_list, pictures_book.rows[0].event_id);
    CHECK(test, pictures_changes(1));
}

static void t_pictures_a_base_is_taken_once(ctest_t *test) {
    static char base[POSTING_PICTURES_ADDRESS_MAX];
    static const char first[] = "https://media.example.test/a/";
    uint16_t len = 0;
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, first, 29), POSTING_PICTURES_BASE_CHANGED);
    CHECK_EQ_U64(test, len, 29);
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, first, 29), POSTING_PICTURES_BASE_SAME);
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, first, 27), POSTING_PICTURES_BASE_CHANGED);
    CHECK_EQ_STR(test, base, "https://media.example.test/");
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, "http://media.example.test/", 26), POSTING_PICTURES_BASE_REFUSED);
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, NULL, 27), POSTING_PICTURES_BASE_REFUSED);
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, first, 257), POSTING_PICTURES_BASE_REFUSED);
    CHECK_EQ_U64(test, len, 27);
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, NULL, 0), POSTING_PICTURES_BASE_CHANGED);
    CHECK_EQ_U64(test, len, 0);
    CHECK_EQ_U64(test, posting_pictures_take_base(base, &len, NULL, 0), POSTING_PICTURES_BASE_SAME);
}

int main(int argc, char **argv) {
    static const ctest_case_t cases[] = {
        {"limits_are_pinned", t_pictures_limits_are_pinned},
        {"every_case_of_the_table", t_pictures_every_case_of_the_table},
        {"an_event_of_the_calendar_is_refused", t_pictures_an_event_of_the_calendar_is_refused},
        {"address_of_256_and_257_bytes", t_pictures_address_of_256_and_257_bytes},
        {"base_matches_at_a_slash_only", t_pictures_base_matches_at_a_slash_only},
        {"no_base_matches_nothing", t_pictures_no_base_matches_nothing},
        {"one_row_outside_the_base_fails_the_list", t_pictures_one_row_outside_the_base_fails_the_list},
        {"set_replace_and_remove", t_pictures_set_replace_and_remove},
        {"a_refused_list_changes_nothing", t_pictures_a_refused_list_changes_nothing},
        {"full_book_never_gives_up_an_open_row", t_pictures_full_book_never_gives_up_an_open_row},
        {"closed_goes_before_unknown_and_oldest_first", t_pictures_closed_goes_before_unknown_and_oldest_first},
        {"two_equal_names_lowest_order_wins", t_pictures_two_equal_names_lowest_order_wins},
        {"would_change_looks_at_used_names_only", t_pictures_would_change_looks_at_used_names_only},
        {"a_base_is_taken_once", t_pictures_a_base_is_taken_once},
    };
    return ctest_run(argc, argv, "posting_pictures", cases, sizeof cases / sizeof cases[0]);
}
