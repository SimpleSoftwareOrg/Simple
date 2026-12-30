#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenblock/tests/drawn_kit.h"

enum { JOIN_TAIL_BYTES = 4096, JOIN_ROOM_BYTES = 8192 };

static unsigned char join_tails[2][JOIN_TAIL_BYTES];
static unsigned char join_room[JOIN_ROOM_BYTES];
static uint32_t join_wanted;

static void join_source_fill(rows *builder, const void *subject) {
    const char *title = subject;
    for (uint32_t index = 0; index < join_wanted; index++) {
        rows_begin(builder, DRAWN_LOANS);
        rows_unsigned_data(builder, DRAWN_KEY_ID, index);
        rows_text_data(builder, DRAWN_KEY_TITLE, core_str_from_cstr(title));
        rows_text_data(builder, DRAWN_KEY_READER, core_str_from_cstr("ZQ-HIDDEN-MARK"));
    }
}

static void join_put(rows *builder, const rows_data *source, const char *prefix) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    char own[ROWS_DIGITS_BYTES + 2];
    while (rows_data_next(source, &place)) {
        core_buf_t text;
        if (!core_buf_init(&text, own, sizeof own)) return;
        core_buf_put_str(&text, core_str_from_cstr(prefix));
        core_buf_put_str(&text, rows_data_text(source, place, core_str_from_cstr("id"), digits));
        rows_begin(builder, DRAWN_JOINED);
        rows_text_data(builder, DRAWN_KEY_ID, core_buf_str(&text));
        rows_text_data(builder, DRAWN_KEY_TITLE, rows_data_text(source, place, core_str_from_cstr("title"), digits));
    }
}

static void join_fill(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    if (joining->read[0]) join_put(builder, &joining->sources[0], "a");
    if (joining->read[1]) join_put(builder, &joining->sources[1], "b");
}

static bool join_read(screenblock_joining *joining, uint32_t place, const char *title) {
    const rows_reply reply = {.fill = join_source_fill, .subject = title};
    uint32_t bytes = 0;
    if (!rows_collect(&reply, join_tails[place], JOIN_TAIL_BYTES, &bytes)) return false;
    joining->read[place] = rows_data_open(&joining->sources[place], join_tails[place], bytes, &drawn_kit_loans);
    return joining->read[place];
}

static drawn_kit *join_begin(void) {
    drawn_kit *kit = drawn_kit_begin();
    kit->drawn.join = join_fill;
    kit->drawn.joined = &drawn_kit_joined;
    kit->drawn.source_count = 2;
    return kit;
}

static uint32_t join_rows(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) count++;
    return count;
}

static bool join_marked(uint32_t bytes) {
    for (uint32_t place = 0; place + 14 <= bytes; place++) {
        if (memcmp(join_room + place, "ZQ-HIDDEN-MARK", 14) == 0) return true;
    }
    return false;
}

static void t_two_sources_become_one_list(ctest_t *test) {
    drawn_kit *kit = join_begin();
    screenblock_joining joining = {.place = join_room, .capacity = JOIN_ROOM_BYTES};
    rows_data joined;
    rows_place found = {0};
    join_wanted = 3;
    CHECK(test, join_read(&joining, 0, "First") && join_read(&joining, 1, "Second"));
    CHECK(test, screenblock_join_run(&kit->drawn, &joining, &joined));
    CHECK_EQ_U64(test, join_rows(&joined), 6);
    CHECK(test, !rows_data_unnamed(&joined, &found) && !rows_data_idless(&joined, &found));
    CHECK(test, !join_marked(joined.bytes));
}

static void t_a_source_that_was_not_read_is_left_to_the_join(ctest_t *test) {
    drawn_kit *kit = join_begin();
    screenblock_joining joining = {.place = join_room, .capacity = JOIN_ROOM_BYTES};
    rows_data joined;
    join_wanted = 3;
    CHECK(test, join_read(&joining, 1, "Second"));
    CHECK(test, screenblock_join_run(&kit->drawn, &joining, &joined));
    CHECK_EQ_U64(test, join_rows(&joined), 3);
}

static void t_a_joined_list_stops_at_forty_and_counts_the_rest(ctest_t *test) {
    drawn_kit *kit = join_begin();
    screenblock_joining joining = {.place = join_room, .capacity = JOIN_ROOM_BYTES};
    rows_data joined;
    join_wanted = 20;
    CHECK(test, join_read(&joining, 0, "First") && join_read(&joining, 1, "Second"));
    CHECK(test, screenblock_join_run(&kit->drawn, &joining, &joined));
    CHECK_EQ_U64(test, join_rows(&joined), 40);
    CHECK_EQ_U64(test, rows_data_rest(&joined, (rows_place){0, joined.bytes}, DRAWN_JOINED), 0);
    join_wanted = 21;
    CHECK(test, join_read(&joining, 0, "First") && join_read(&joining, 1, "Second"));
    CHECK(test, screenblock_join_run(&kit->drawn, &joining, &joined));
    CHECK_EQ_U64(test, join_rows(&joined), 40);
    CHECK_EQ_U64(test, rows_data_rest(&joined, (rows_place){0, joined.bytes}, DRAWN_JOINED), 2);
}

static void t_a_join_without_room_or_without_a_function_gives_nothing(ctest_t *test) {
    drawn_kit *kit = join_begin();
    screenblock_joining joining = {.place = join_room, .capacity = JOIN_ROOM_BYTES};
    rows_data joined;
    join_wanted = 1;
    CHECK(test, join_read(&joining, 0, "First"));
    CHECK(test, screenblock_join_run(&kit->drawn, &joining, &joined));
    joining.capacity = joined.bytes;
    CHECK(test, screenblock_join_run(&kit->drawn, &joining, &joined));
    joining.capacity--;
    CHECK(test, !screenblock_join_run(&kit->drawn, &joining, &joined));
    joining.place = NULL;
    CHECK(test, !screenblock_join_run(&kit->drawn, &joining, &joined));
    joining.place = join_room;
    kit->drawn.join = NULL;
    CHECK(test, !screenblock_join_run(&kit->drawn, &joining, &joined));
}

CTEST_SUITE("screenblock_join", {"two_sources_become_one_list", t_two_sources_become_one_list},
            {"a_source_that_was_not_read_is_left_to_the_join", t_a_source_that_was_not_read_is_left_to_the_join},
            {"a_joined_list_stops_at_forty_and_counts_the_rest", t_a_joined_list_stops_at_forty_and_counts_the_rest},
            {"a_join_without_room_or_without_a_function_gives_nothing", t_a_join_without_room_or_without_a_function_gives_nothing})
