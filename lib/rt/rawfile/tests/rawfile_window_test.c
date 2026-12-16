#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_walk_model.h"

enum {
    WINDOW = FIXTURE_GROUP_MAX + RAWFILE_COMMIT_BYTES,
    FILL_LEN = 4000,
    SMALL = FIXTURE_LEN,
    SWEEP = 320,
    MANY_GROUPS = 1200,
    FEW_WINDOWS = 8
};

typedef enum { LEAVE = 0, GROW, SHORTEN, REMOVE } change_kind;

typedef struct change_plan {
    change_kind kind;
    uint32_t in_window;
    uint32_t bytes;
} change_plan;

static walk_model_image g_image;
static walk_model_answer g_expected;
static walk_model_answer g_actual;
static change_plan g_plan;
static uint32_t g_windows;
static uint64_t g_window_at;
static rawfile g_file;

static bool change_file(void) {
    if (g_plan.kind == GROW) return fixture_append_raw(g_image.bytes + g_image.size, g_plan.bytes);
    if (g_plan.kind == SHORTEN) return simfs_truncate(fixture_fs(), fixture_name(), g_plan.bytes) == PORTS_KFS_OK;
    if (g_plan.kind == REMOVE) return simfs_remove(fixture_fs(), fixture_name()) == PORTS_KFS_OK;
    return true;
}

static bool visit(void *context, const rawfile_record *record) {
    uint64_t window_at = record->offset - (uint64_t)(record->bytes - fixture_buffer());
    if (window_at != g_window_at) {
        g_window_at = window_at;
        g_windows++;
        if (g_windows == g_plan.in_window && !change_file()) return false;
    }
    return walk_model_visit(context, record);
}

static void open_image(bool read_only) {
    static rawfile_guard guard;
    rawfile_open_args args = fixture_args(&guard, NULL);
    rawfile_opened opened;
    guard.poisoned = false;
    g_windows = 0;
    g_window_at = 0;
    args.read_only = read_only;
    args.visit = visit;
    args.context = &g_actual;
    memset(&g_actual, 0, sizeof g_actual);
    g_actual.image = &g_image;
    g_actual.result = rawfile_open(&g_file, &args, &opened);
    g_actual.groups = opened.groups;
    g_actual.end = opened.end;
    g_actual.torn_bytes = opened.torn_bytes;
    rawfile_close(&g_file);
}

static void run(change_plan plan) {
    g_plan = plan;
    open_image(true);
}

static bool put_image(void) {
    walk_model_expect(&g_image, &g_expected);
    return fixture_start() && fixture_replace_raw(g_image.bytes, g_image.size);
}

static bool answers_agree(void) {
    if (!put_image()) return false;
    run((change_plan){LEAVE, 0, 0});
    if (!walk_model_same(&g_expected, &g_actual)) return false;
    open_image(false);
    return walk_model_same(&g_expected, &g_actual);
}

static bool fill_up_to(uint32_t end) {
    uint32_t step = walk_model_group_bytes(1, FILL_LEN);
    while (end - g_image.size > 2 * step) {
        if (!walk_model_group(&g_image, 1, FILL_LEN)) return false;
    }
    return walk_model_group(&g_image, 1, end - g_image.size - walk_model_group_bytes(1, 0)) && g_image.size == end;
}

static bool small_groups(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!walk_model_group(&g_image, 3, SMALL)) return false;
    }
    return true;
}

static void t_small_groups_share_a_window(ctest_t *test) {
    CHECK(test, walk_model_start(&g_image));
    CHECK(test, small_groups(MANY_GROUPS));
    CHECK(test, g_image.size > 4 * WINDOW);
    CHECK(test, put_image());
    run((change_plan){LEAVE, 0, 0});
    CHECK(test, walk_model_same(&g_expected, &g_actual));
    CHECK_EQ_U64(test, g_actual.groups, MANY_GROUPS);
    CHECK_EQ_U64(test, g_actual.result, RAWFILE_OK);
    CHECK(test, g_windows > 4 && g_windows <= FEW_WINDOWS);
}

static void t_groups_and_records_end_at_every_place_around_the_windows_end(ctest_t *test) {
    for (uint32_t back = 0; back <= 2 * SWEEP; back += 8) {
        CHECK(test, walk_model_start(&g_image));
        CHECK(test, fill_up_to(RAWFILE_HEADER_BYTES + WINDOW + SWEEP - back));
        CHECK(test, small_groups(6));
        CHECK(test, answers_agree());
        CHECK_EQ_U64(test, g_actual.result, RAWFILE_OK);
        CHECK_EQ_U64(test, g_actual.end, g_image.size);
    }
}

static void t_a_group_ends_exactly_at_the_windows_end(ctest_t *test) {
    CHECK(test, walk_model_start(&g_image));
    CHECK(test, fill_up_to(RAWFILE_HEADER_BYTES + WINDOW));
    CHECK(test, answers_agree());
    CHECK_EQ_U64(test, g_actual.end, RAWFILE_HEADER_BYTES + WINDOW);
    CHECK(test, fill_up_to(RAWFILE_HEADER_BYTES + 2 * WINDOW));
    CHECK(test, small_groups(2));
    CHECK(test, answers_agree());
    CHECK_EQ_U64(test, g_actual.result, RAWFILE_OK);
    CHECK_EQ_U64(test, g_actual.end, g_image.size);
}

static void t_a_record_larger_than_what_is_left_of_the_window_is_read_whole(ctest_t *test) {
    uint32_t largest = RAWFILE_ORIGIN_WINDOW_BYTES - rawfile_event_bytes(RAWFILE_EVENT, 0);
    for (uint32_t left = 0; left <= 4096; left += 64) {
        CHECK(test, walk_model_start(&g_image));
        CHECK(test, fill_up_to(RAWFILE_HEADER_BYTES + WINDOW - left));
        CHECK(test, walk_model_group(&g_image, 1, largest - 8 * (left % 5)));
        CHECK(test, small_groups(2));
        CHECK(test, answers_agree());
        CHECK_EQ_U64(test, g_actual.result, RAWFILE_OK);
        CHECK_EQ_U64(test, g_actual.end, g_image.size);
    }
}

static bool longer_than_a_window(uint32_t windows) {
    return walk_model_start(&g_image) && fill_up_to(RAWFILE_HEADER_BYTES + windows * WINDOW - 400) && small_groups(4);
}

static void t_a_tail_torn_at_every_byte_of_the_last_group_is_the_same_answer(ctest_t *test) {
    uint32_t last = walk_model_group_bytes(3, SMALL);
    uint32_t whole = 0;
    CHECK(test, longer_than_a_window(2));
    whole = g_image.size;
    for (uint32_t torn = 1; torn < last; torn++) {
        g_image.size = whole - last + torn;
        CHECK(test, answers_agree());
        CHECK_EQ_U64(test, g_actual.result, RAWFILE_OK);
        CHECK_EQ_U64(test, g_actual.torn_bytes, torn);
        CHECK_EQ_U64(test, g_actual.end, whole - last);
    }
}

static void damage_from(ctest_t *test, uint32_t from, uint32_t bytes) {
    for (uint32_t offset = from; offset < from + bytes; offset++) {
        g_image.bytes[offset] ^= 0x10u;
        CHECK(test, answers_agree());
        CHECK_EQ_U64(test, g_actual.result, RAWFILE_CORRUPT);
        CHECK(test, g_actual.end <= offset);
        g_image.bytes[offset] ^= 0x10u;
    }
}

static void t_a_changed_byte_in_the_middle_or_at_a_window_is_corrupt(ctest_t *test) {
    CHECK(test, longer_than_a_window(1));
    CHECK(test, fill_up_to(RAWFILE_HEADER_BYTES + 2 * WINDOW));
    CHECK(test, small_groups(2));
    CHECK(test, answers_agree());
    damage_from(test, RAWFILE_HEADER_BYTES + WINDOW - 300, 600);
    damage_from(test, RAWFILE_HEADER_BYTES, 64);
    damage_from(test, RAWFILE_HEADER_BYTES + WINDOW / 2, 64);
}

static bool grows_the_same(uint32_t seen, uint32_t whole) {
    for (uint32_t window = 1; window <= 2; window++) {
        g_image.size = seen;
        if (!put_image()) return false;
        run((change_plan){GROW, window, whole - seen});
        if (g_windows < window || fixture_size() != whole) return false;
        if (!walk_model_same(&g_expected, &g_actual)) return false;
    }
    return true;
}

static void t_a_file_that_grows_while_it_is_read_answers_for_its_first_size(ctest_t *test) {
    uint32_t last = walk_model_group_bytes(3, SMALL);
    uint32_t whole = 0;
    CHECK(test, longer_than_a_window(2));
    CHECK(test, small_groups(2));
    whole = g_image.size;
    for (uint32_t later = 8; later <= 2 * last; later += 8) {
        CHECK(test, grows_the_same(whole - later, whole));
        CHECK_EQ_U64(test, g_actual.result, RAWFILE_OK);
        CHECK_EQ_U64(test, g_actual.end + g_actual.torn_bytes, whole - later);
    }
}

static void check_stops(ctest_t *test, change_plan plan) {
    CHECK(test, put_image());
    run(plan);
    CHECK_EQ_U64(test, g_windows, plan.in_window);
    CHECK_EQ_U64(test, g_actual.result, RAWFILE_IO);
    CHECK(test, g_actual.count > 0 && g_actual.count < g_expected.count);
    CHECK(test, walk_model_prefix(&g_expected, &g_actual));
}

static void t_a_short_or_failed_read_is_an_io_error_in_every_window(ctest_t *test) {
    uint32_t windows = 0;
    CHECK(test, longer_than_a_window(3));
    CHECK(test, put_image());
    run((change_plan){LEAVE, 0, 0});
    windows = g_windows;
    CHECK(test, windows >= 3);
    for (uint32_t window = 1; window < windows; window++) {
        check_stops(test, (change_plan){REMOVE, window, 0});
        check_stops(test, (change_plan){SHORTEN, window, RAWFILE_HEADER_BYTES});
        check_stops(test, (change_plan){SHORTEN, window, RAWFILE_HEADER_BYTES + window * WINDOW + 8});
    }
    CHECK(test, put_image());
    run((change_plan){REMOVE, windows, 0});
    CHECK(test, walk_model_same(&g_expected, &g_actual));
}

CTEST_SUITE("rawfile_window",
            {"small_groups_share_a_window", t_small_groups_share_a_window},
            {"groups_and_records_end_at_every_place_around_the_windows_end",
             t_groups_and_records_end_at_every_place_around_the_windows_end},
            {"a_group_ends_exactly_at_the_windows_end", t_a_group_ends_exactly_at_the_windows_end},
            {"a_record_larger_than_what_is_left_of_the_window_is_read_whole",
             t_a_record_larger_than_what_is_left_of_the_window_is_read_whole},
            {"a_tail_torn_at_every_byte_of_the_last_group_is_the_same_answer",
             t_a_tail_torn_at_every_byte_of_the_last_group_is_the_same_answer},
            {"a_changed_byte_in_the_middle_or_at_a_window_is_corrupt",
             t_a_changed_byte_in_the_middle_or_at_a_window_is_corrupt},
            {"a_file_that_grows_while_it_is_read_answers_for_its_first_size",
             t_a_file_that_grows_while_it_is_read_answers_for_its_first_size},
            {"a_short_or_failed_read_is_an_io_error_in_every_window",
             t_a_short_or_failed_read_is_an_io_error_in_every_window})
