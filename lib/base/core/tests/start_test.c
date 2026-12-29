/* CORE_BUF_START and CORE_ARENA_START. What must not compile (a pointer, an empty array) is refused by their static assertion. */
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"

typedef struct store_t {
    char s[64];
    char guard[8];
} store_t;

static void store_fill(store_t *st) { memset(st, 'Z', sizeof *st); }

static void check_untouched_from(ctest_t *t, const store_t *st, size_t from) {
    for (size_t i = from; i < sizeof st->s; i++) CHECK_EQ_U64(t, (unsigned char)st->s[i], 'Z');
    for (size_t i = 0; i < sizeof st->guard; i++) CHECK_EQ_U64(t, (unsigned char)st->guard[i], 'Z');
}

static void buffer_takes_the_whole_array(ctest_t *t) {
    store_t st;
    core_buf_t b;
    store_fill(&st);
    CORE_BUF_START(&b, st.s);
    CHECK_EQ_U64(t, core_buf_len(&b), 0);
    CHECK(t, core_buf_str(&b).ptr == st.s);
    check_untouched_from(t, &st, 1);
    for (size_t i = 0; i < sizeof st.s - 1u; i++) core_buf_put_char(&b, 'x');
    CHECK(t, !core_buf_overflow(&b));
    core_buf_put_char(&b, 'x');
    CHECK(t, core_buf_overflow(&b));
    check_untouched_from(t, &st, sizeof st.s);
    CORE_BUF_START(&b, st.s);
    CHECK(t, !core_buf_overflow(&b));
    CHECK(t, core_str_eq(core_buf_str(&b), core_str_from_cstr("")));
}

static void buffer_without_builder_changes_nothing(ctest_t *t) {
    store_t st;
    store_fill(&st);
    CORE_BUF_START(NULL, st.s);
    check_untouched_from(t, &st, 0);
    core_buf_start(NULL, st.s, sizeof st.s);
    check_untouched_from(t, &st, 0);
}

static void buffer_without_memory_starts_overflowed(ctest_t *t) {
    store_t st;
    core_buf_t b;
    store_fill(&st);
    core_buf_start(&b, st.s, sizeof st.s);
    core_buf_put_char(&b, 'x');
    CHECK(t, !core_buf_overflow(&b));
    core_buf_start(&b, NULL, sizeof st.s);
    CHECK(t, core_buf_overflow(&b));
    core_buf_put_char(&b, 'y');
    CHECK(t, core_buf_overflow(&b));
    CHECK_EQ_U64(t, core_buf_len(&b), 0);
    CHECK_EQ_STR(t, core_buf_cstr(&b), "");
    core_buf_start(&b, NULL, 0);
    CHECK(t, !core_buf_overflow(&b));
}

static void arena_takes_the_whole_array(ctest_t *t) {
    static unsigned char room[24];
    core_arena_t a = {0};
    CORE_ARENA_START(&a, room);
    CHECK_EQ_U64(t, core_arena_capacity(&a), sizeof room);
    CHECK(t, core_arena_alloc(&a, sizeof room, 1) == room);
    CORE_ARENA_START(NULL, room);
    core_arena_start_sized(&a, NULL, sizeof room);
    CHECK_EQ_U64(t, core_arena_used(&a), sizeof room);
    CORE_ARENA_START(&a, room);
    CHECK_EQ_U64(t, core_arena_used(&a), 0);
}

CTEST_SUITE("start",
    {"buffer_takes_the_whole_array", buffer_takes_the_whole_array},
    {"buffer_without_builder_changes_nothing", buffer_without_builder_changes_nothing},
    {"buffer_without_memory_starts_overflowed", buffer_without_memory_starts_overflowed},
    {"arena_takes_the_whole_array", arena_takes_the_whole_array})
