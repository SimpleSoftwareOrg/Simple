#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/splice/tests/splice_kit.h"

typedef struct splice_try {
    size_t place;
    size_t removed;
    const char *bytes;
    const char *wanted;
} splice_try;

static char g_storage[64];
static core_buf_t g_into;

static void start(size_t room, const char *kept) {
    memset(g_storage, 0x5A, sizeof g_storage);
    (void)core_buf_init(&g_into, g_storage, room);
    core_buf_put_str(&g_into, splice_kit_text(kept));
}

static splice_answer apply(size_t place, size_t removed, const char *bytes) {
    splice_change change = {place, removed, splice_kit_text(bytes)};
    return splice_apply(splice_kit_text("abcde"), &change, &g_into);
}

static void a_piece_is_put_in(ctest_t *test) {
    static const splice_try tries[] = {
        {0, 0, "x", "xabcde"}, {5, 0, "x", "abcdex"}, {1, 3, "xy", "axye"}, {0, 5, "", ""}, {5, 0, "", "abcde"},
    };
    for (size_t index = 0; index < sizeof tries / sizeof tries[0]; index++) {
        start(sizeof g_storage, "");
        CHECK_EQ_I64(test, apply(tries[index].place, tries[index].removed, tries[index].bytes), SPLICE_APPLIED);
        CHECK_EQ_STR(test, core_buf_cstr(&g_into), tries[index].wanted);
    }
}

static void a_piece_that_does_not_fit_is_refused(ctest_t *test) {
    static const size_t tries[][2] = {{6, 0}, {5, 1}, {0, 6}, {4, 2}, {SIZE_MAX, 0}, {1, SIZE_MAX}, {3, SIZE_MAX - 1}};
    for (size_t index = 0; index < sizeof tries / sizeof tries[0]; index++) {
        start(sizeof g_storage, "kept");
        CHECK_EQ_I64(test, apply(tries[index][0], tries[index][1], "x"), SPLICE_NO_FIT);
        CHECK_EQ_STR(test, core_buf_cstr(&g_into), "kept");
        CHECK(test, !core_buf_overflow(&g_into));
    }
}

static void a_room_that_is_too_small_is_refused(ctest_t *test) {
    static const size_t rooms[] = {4, 1, 0};
    start(5, "");
    CHECK_EQ_I64(test, apply(1, 3, "xy"), SPLICE_APPLIED);
    CHECK_EQ_STR(test, core_buf_cstr(&g_into), "axye");
    for (size_t index = 0; index < sizeof rooms / sizeof rooms[0]; index++) {
        start(rooms[index], "");
        CHECK_EQ_I64(test, apply(1, 3, "xy"), SPLICE_NO_ROOM);
        CHECK_EQ_U64(test, core_buf_len(&g_into), 0);
        CHECK(test, !core_buf_overflow(&g_into));
        CHECK_EQ_I64(test, g_storage[rooms[index]], 0x5A);
    }
    CHECK_EQ_I64(test, apply(0, 5, ""), SPLICE_APPLIED);
    CHECK_EQ_U64(test, core_buf_len(&g_into), 0);
    CHECK(test, !core_buf_overflow(&g_into));
}

static void a_refusal_leaves_the_text_as_it_was(ctest_t *test) {
    start(8, "kept");
    CHECK_EQ_I64(test, apply(1, 3, "xy"), SPLICE_NO_ROOM);
    CHECK_EQ_STR(test, core_buf_cstr(&g_into), "kept");
    CHECK_EQ_I64(test, apply(9, 9, "xy"), SPLICE_NO_FIT);
    CHECK_EQ_STR(test, core_buf_cstr(&g_into), "kept");
    CHECK_EQ_U64(test, core_buf_len(&g_into), 4);
    CHECK(test, !core_buf_overflow(&g_into));
    core_buf_put_char(&g_into, '+');
    CHECK_EQ_STR(test, core_buf_cstr(&g_into), "kept+");
}

static void a_text_that_had_run_over_stays_so(ctest_t *test) {
    start(5, "kept");
    core_buf_put_char(&g_into, '+');
    CHECK_EQ_I64(test, apply(0, 5, ""), SPLICE_NO_ROOM);
    CHECK_EQ_STR(test, core_buf_cstr(&g_into), "kept");
    CHECK(test, core_buf_overflow(&g_into));
}

static void what_stood_there_stays_in_front(ctest_t *test) {
    start(sizeof g_storage, "kept");
    CHECK_EQ_I64(test, apply(1, 3, "xy"), SPLICE_APPLIED);
    CHECK_EQ_STR(test, core_buf_cstr(&g_into), "keptaxye");
}

CTEST_SUITE("splice_apply", {"a_piece_is_put_in", a_piece_is_put_in},
            {"a_piece_that_does_not_fit_is_refused", a_piece_that_does_not_fit_is_refused},
            {"a_room_that_is_too_small_is_refused", a_room_that_is_too_small_is_refused},
            {"a_refusal_leaves_the_text_as_it_was", a_refusal_leaves_the_text_as_it_was},
            {"a_text_that_had_run_over_stays_so", a_text_that_had_run_over_stays_so},
            {"what_stood_there_stays_in_front", what_stood_there_stays_in_front})
