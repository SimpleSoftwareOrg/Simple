#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/disk_words/disk_words.h"

static const uint64_t ONE_MIB = UINT64_C(1048576);
static const uint64_t ONE_GIB = UINT64_C(1073741824);
static const int64_t SEC_US = INT64_C(1000000);
static const int64_t MIN_US = INT64_C(60000000);
static const int64_t EPOCH_US = INT64_C(1700000000000000);

static disk_book book;
static disk_book other_book;
static char out_room[DISK_WORDS_BYTES + 64];
static char other_room[DISK_WORDS_BYTES + 64];
static core_buf_t out_buf;
static core_buf_t other_buf;

static void reset_out(void) {
    (void)core_buf_init(&out_buf, out_room, sizeof out_room);
}

static void add_place_full(disk_book *target, const run_disk_free *event, const char *path, int64_t when_us) {
    run_disk_free copy = *event;
    copy.path_bytes = strlen(path) & UINT16_MAX;
    ev_head head = {.time_us = when_us, .len = RUN_DISK_FREE_BYTES + copy.path_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)path, .len = copy.path_bytes};
    disk_book_take_free(target, &head, &copy, tail);
}

static void add_place(uint8_t root, const char *path, uint64_t free_bytes, uint64_t size_bytes) {
    run_disk_free event = {.free = free_bytes, .size = size_bytes, .root = root};
    add_place_full(&book, &event, path, EPOCH_US);
}

static void add_folder(disk_book *target, const run_disk_size *event, const char *name, int64_t when_us) {
    run_disk_size copy = *event;
    copy.name_bytes = strlen(name) & UINT16_MAX;
    ev_head head = {.time_us = when_us, .len = RUN_DISK_SIZE_BYTES + copy.name_bytes};
    ev_bytes tail = {.bytes = (const unsigned char *)name, .len = copy.name_bytes};
    disk_book_take_size(target, &head, &copy, tail);
}

static bool text_has(const char *needle) {
    return core_str_find(core_buf_str(&out_buf), core_str_from_cstr(needle)) != CORE_NPOS;
}

static void t_a_name_that_looks_like_a_key_is_starred(ctest_t *test) {
    static const char fake_key[] = "ghp_0123456789abcdef0123456789";
    run_disk_size row = {.number = 70, .bytes = ONE_GIB, .root = 0, .cut = 1};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
    add_folder(&book, &row, fake_key, EPOCH_US);
    reset_out();
    disk_words_say(&out_buf, &view);
    CHECK(test, !text_has("ghp_"));
    CHECK(test, text_has("******************************..."));
}

static void t_a_path_is_never_said(ctest_t *test) {
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    add_place(3, "/srv/made-up/pool", 10u * ONE_GIB, 20u * ONE_GIB);
    add_place(4, "/", 10u * ONE_GIB, 20u * ONE_GIB);
    add_place(5, "/pool/", 10u * ONE_GIB, 20u * ONE_GIB);
    reset_out();
    disk_words_say(&out_buf, &view);
    CHECK(test, text_has("Place 3 (pool):"));
    CHECK(test, text_has("Place 4:"));
    CHECK(test, text_has("Place 5 (pool):"));
    CHECK(test, !text_has("/srv"));
    CHECK(test, !text_has("made-up"));
    CHECK(test, !text_has("/pool/"));
}

static void t_the_rest_is_never_below_zero(ctest_t *test) {
    run_disk_size row = {.number = 10, .bytes = 15u * ONE_GIB, .root = 0};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
    add_folder(&book, &row, "big", EPOCH_US);
    reset_out();
    disk_words_say(&out_buf, &view);
    CHECK(test, text_has(": 1 folder listed, 15.0 GiB\n"));
}

static void t_at_least_and_at_most(ctest_t *test) {
    run_disk_size part = {.number = 10, .bytes = 2u * ONE_GIB, .root = 0, .state = RUN_DISK_STATE_DEPTH};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
    add_folder(&book, &part, "deep", EPOCH_US);
    reset_out();
    disk_words_say(&out_buf, &view);
    CHECK(test, text_has("listed, at least 2.0 GiB, at most 8.0 GiB of what is used"));
    CHECK(test, text_has("At least 2.0 GiB, the factory's work folder: deep"));
}

static void t_a_place_with_nothing_measured(ctest_t *test) {
    run_disk_size found = {.number = 10, .root = 0, .state = RUN_DISK_STATE_FOUND};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
    add_folder(&book, &found, "one", EPOCH_US);
    found.number = 11;
    add_folder(&book, &found, "two", EPOCH_US);
    reset_out();
    disk_words_say(&out_buf, &view);
    CHECK(test, text_has(": 2 folders listed, 2 not measured yet, at most 10.0 GiB of what is used on this disk is not in this list\n"));
}

static void t_sizes_in_words(ctest_t *test) {
    static const uint64_t values[] = {0, ONE_MIB, 102u * ONE_MIB, ONE_GIB / 10u + 1u,
                                      UINT64_C(1023) * ONE_GIB + (9u * ONE_GIB + 9u) / 10u, UINT64_MAX};
    static const char *const wants[] = {"\n0 MiB, the f", "\n1 MiB, the f", "\n102 MiB, the f", "\n0.1 GiB, the f", "\n1023 GiB, the f",
                                        "\n17179869183 GiB, the f"};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    for (size_t idx = 0; idx < sizeof values / sizeof values[0]; idx++) {
        run_disk_size row = {.number = 10 + idx, .bytes = values[idx], .root = 0};
        disk_book_init(&book);
        add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
        add_folder(&book, &row, "item", EPOCH_US);
        reset_out();
        disk_words_say(&out_buf, &view);
        CHECK(test, text_has(wants[idx]));
    }
}

static void t_ages_in_words(ctest_t *test) {
    static const int64_t offsets[] = {-10 * SEC_US, 0, 119 * SEC_US, 120 * SEC_US, 7199 * SEC_US,
                                      7200 * SEC_US, 172799 * SEC_US, 172800 * SEC_US};
    static const char *const wants[] = {"folder: aged", "folder: aged", "read 119 s ago: aged", "read 2 min ago: aged",
                                        "read 119 min ago: aged", "read 2 h ago: aged", "read 47 h ago: aged", "read 2 days ago: aged"};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    for (size_t idx = 0; idx < sizeof offsets / sizeof offsets[0]; idx++) {
        run_disk_size row = {.number = 10, .bytes = ONE_GIB, .root = 0};
        disk_book_init(&book);
        add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
        add_folder(&book, &row, "aged", EPOCH_US - offsets[idx]);
        view.last_read_us = EPOCH_US - offsets[idx];
        reset_out();
        disk_words_say(&out_buf, &view);
        CHECK(test, text_has(wants[idx]));
    }
}

static void t_the_order_is_always_the_same(ctest_t *test) {
    run_disk_size first = {.number = 100, .bytes = 5u * ONE_GIB, .root = 0};
    run_disk_size second = {.number = 200, .bytes = 5u * ONE_GIB, .root = 0};
    disk_words_view view_one = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_words_view view_two = {.book = &other_book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    disk_book_init(&other_book);
    add_place_full(&book, &(run_disk_free){.free = 10u * ONE_GIB, .size = 20u * ONE_GIB, .root = 0}, "/work/factory", EPOCH_US);
    add_place_full(&other_book, &(run_disk_free){.free = 10u * ONE_GIB, .size = 20u * ONE_GIB, .root = 0}, "/work/factory", EPOCH_US);
    add_folder(&book, &first, "alpha", EPOCH_US);
    add_folder(&book, &second, "beta", EPOCH_US);
    add_folder(&other_book, &second, "beta", EPOCH_US);
    add_folder(&other_book, &first, "alpha", EPOCH_US);
    reset_out();
    (void)core_buf_init(&other_buf, other_room, sizeof other_room);
    disk_words_say(&out_buf, &view_one);
    disk_words_say(&other_buf, &view_two);
    CHECK_EQ_STR(test, core_buf_cstr(&out_buf), core_buf_cstr(&other_buf));
}

static void say_with_free(uint64_t free_bytes, uint8_t level) {
    run_disk_free place = {.free = free_bytes, .size = 200u * ONE_GIB, .floor = 50u * ONE_GIB, .root = 0, .level = level};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    add_place_full(&book, &place, "/work/factory", EPOCH_US);
    reset_out();
    disk_words_say(&out_buf, &view);
}

static void start_fall(int64_t ago_us, uint64_t from_bytes) {
    run_disk_free place = {.free = from_bytes, .size = 200u * ONE_GIB, .floor = 50u * ONE_GIB, .root = 0};
    disk_book_init(&book);
    add_place_full(&book, &place, "/work/factory", EPOCH_US - ago_us);
}

static void t_time_left_is_said(ctest_t *test) {
    start_fall(30 * MIN_US, 100u * ONE_GIB);
    say_with_free(80u * ONE_GIB, RUN_DISK_ENOUGH);
    CHECK(test, text_has("at this pace the limit is reached in about 45 min"));
    say_with_free(105u * ONE_GIB, RUN_DISK_ENOUGH);
    CHECK(test, !text_has("at this pace the limit is reached"));
    say_with_free(40u * ONE_GIB, RUN_DISK_BELOW);
    CHECK(test, text_has("below the limit"));
    CHECK(test, !text_has("at this pace the limit is reached"));
    start_fall(5 * MIN_US, 100u * ONE_GIB);
    say_with_free(80u * ONE_GIB, RUN_DISK_ENOUGH);
    CHECK(test, !text_has("at this pace the limit is reached"));
}

static void fill_longest_lines(void) {
    char path[RUN_DISK_PATH_MAX + 1];
    char name[RUN_DISK_NAME_MAX + 1];
    run_disk_free place = {.free = UINT64_MAX, .size = UINT64_MAX, .floor = UINT64_MAX, .root = 7, .level = RUN_DISK_BELOW};
    run_disk_size row = {.number = UINT64_MAX, .bytes = UINT64_MAX, .run_id = UINT64_MAX, .root = 7,
                         .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_MIRROR_TOO_NEW, .cut = 1};
    memset(path, 'p', RUN_DISK_PATH_MAX);
    path[0] = '/';
    path[RUN_DISK_PATH_MAX] = '\0';
    memset(name, 'n', RUN_DISK_NAME_MAX);
    name[RUN_DISK_NAME_MAX] = '\0';
    disk_book_init(&book);
    add_place_full(&book, &place, path, 1);
    place.state = RUN_DISK_STATE_UNREADABLE;
    add_place_full(&book, &place, path, 1);
    add_folder(&book, &row, name, 1);
    row = (run_disk_size){.number = 1, .bytes = UINT64_MAX, .root = 7, .state = RUN_DISK_STATE_TIME, .cut = 1};
    add_folder(&book, &row, name, 1);
}

static void t_the_longest_lines_are_whole(ctest_t *test) {
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = 1, .watch = 1};
    fill_longest_lines();
    reset_out();
    disk_words_say(&out_buf, &view);
    CHECK(test, text_has("): cannot be read (19675 days ago), last known free 17179869183 GiB of 17179869183 GiB, "
                         "limit 17179869183 GiB, below the limit\n"));
    CHECK(test, text_has("): 2 folders listed, at least 17179869183 GiB\n"));
    CHECK(test, text_has("), read 19675 days ago: "));
    CHECK(test, text_has("), can go, read 19675 days ago: "));
    CHECK(test, text_has("), a copy set aside or changed in the last 7 days, run 18446744073709551615: "));
}

static void check_unique_words(ctest_t *test, const char *const *words, uint8_t count) {
    for (uint8_t idx = 0; idx < count; idx++) {
        CHECK(test, words[idx] != NULL && words[idx][0] != '\0');
        for (uint8_t prev = 0; prev < idx; prev++) CHECK(test, strcmp(words[idx], words[prev]) != 0);
    }
}

static void t_every_label_and_reason_has_words(ctest_t *test) {
    const char *labels[4];
    const char *reasons[DISK_REASON_COUNT];
    for (uint8_t idx = 0; idx < 4u; idx++) labels[idx] = disk_words_label(idx);
    check_unique_words(test, labels, 4u);
    CHECK_EQ_STR(test, disk_words_label(4), "unknown");
    CHECK_EQ_STR(test, disk_words_label(255), "unknown");
    for (uint8_t idx = 0; idx < DISK_REASON_COUNT; idx++) reasons[idx] = disk_words_reason(idx);
    check_unique_words(test, reasons, DISK_REASON_COUNT);
    CHECK_EQ_STR(test, disk_words_reason(18), "no reason known");
    CHECK_EQ_STR(test, disk_words_reason(255), "no reason known");
}

static void say_growth(uint64_t more) {
    run_disk_size row = {.number = 10, .bytes = ONE_GIB, .root = 0};
    disk_words_view view = {.book = &book, .now_us = EPOCH_US, .last_read_us = EPOCH_US, .watch = 1};
    disk_book_init(&book);
    add_place(0, "/work/factory", 10u * ONE_GIB, 20u * ONE_GIB);
    add_folder(&book, &row, "slow", EPOCH_US - 120 * MIN_US);
    row.bytes += more;
    add_folder(&book, &row, "slow", EPOCH_US);
    reset_out();
    disk_words_say(&out_buf, &view);
}

static void t_growth_begins_at_one_mib_an_hour(ctest_t *test) {
    say_growth(2u * ONE_MIB - 2u);
    CHECK(test, text_has("No folder grows by 1 MiB/h or more.") && !text_has("0 MiB"));
    say_growth(2u * ONE_MIB);
    CHECK(test, text_has("Fastest growing folders:\n1 MiB/h, "));
}

CTEST_SUITE("disk_words_more",
            {"growth_begins_at_one_mib_an_hour", t_growth_begins_at_one_mib_an_hour},
            {"a_name_that_looks_like_a_key_is_starred", t_a_name_that_looks_like_a_key_is_starred},
            {"a_path_is_never_said", t_a_path_is_never_said},
            {"the_rest_is_never_below_zero", t_the_rest_is_never_below_zero},
            {"at_least_and_at_most", t_at_least_and_at_most},
            {"a_place_with_nothing_measured", t_a_place_with_nothing_measured},
            {"sizes_in_words", t_sizes_in_words},
            {"ages_in_words", t_ages_in_words},
            {"the_order_is_always_the_same", t_the_order_is_always_the_same},
            {"time_left_is_said", t_time_left_is_said},
            {"the_longest_lines_are_whole", t_the_longest_lines_are_whole},
            {"every_label_and_reason_has_words", t_every_label_and_reason_has_words})
