#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/screensheet.h"

enum { ORDER_MOST = 40, CLOSED_MOST = 40, ADDED_MOST = 12, SET_MOST = 32, SIZE_MOST = 40 };
enum { ORDER_LIST, CLOSED_LIST, ADDED_LIST, SET_LIST, SIZE_LIST, LISTS };
enum { CLUB_MAX = 1024, EVENT_MAX = 4096, TEXT_BYTES = 8192, ROOM_BYTES = 64, GUARD_BYTES = 16 };

typedef struct page_shape {
    int name_bytes;
    int value_bytes;
    const char *title;
    size_t bytes;
} page_shape;

static const char *const HEADS[LISTS] = {"order", "closed", "added", "set", "size"};
static const size_t MOST[LISTS] = {ORDER_MOST, CLOSED_MOST, ADDED_MOST, SET_MOST, SIZE_MOST};
static const page_shape SHORT_PAGE = {8, 8, "Friday 8", 2653};
static const page_shape LONG_PAGE = {24, 48,
                                     "\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac"
                                     "\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac"
                                     "\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac\xe2\x82\xac"
                                     "\xe2\x82\xac\xe2\x82\xac"
                                     "a",
                                     7149};

static screensheet g_sheet;
static char g_room[ROOM_BYTES + GUARD_BYTES];
static char g_text[TEXT_BYTES];
static char g_out[TEXT_BYTES];

static void sfull_put_name(core_buf_t *text, const page_shape *shape, size_t list, size_t index) {
    static char name[32];
    const char *letters = list == CLOSED_LIST ? "ccccccccccccccccccccc" : "aaaaaaaaaaaaaaaaaaaaa";
    int wrote = snprintf(name, sizeof name, " %.*s%03zu", shape->name_bytes - 3, letters, index);
    if (wrote > 0) core_buf_put_str(text, core_str_from_cstr(name));
}

static void sfull_put_head(core_buf_t *text, const char *head) {
    if (core_buf_len(text) > 0) core_buf_put_char(text, '\n');
    core_buf_put_str(text, core_str_from_cstr(head));
}

static void sfull_put_names(core_buf_t *text, const page_shape *shape, size_t list, size_t count) {
    sfull_put_head(text, HEADS[list]);
    for (size_t index = 0; index < count; index++) sfull_put_name(text, shape, list, index);
}

static void sfull_put_value(core_buf_t *text, const page_shape *shape) {
    core_buf_put_char(text, ' ');
    for (int index = 0; index < shape->value_bytes; index++) core_buf_put_char(text, 'v');
}

static void sfull_put_entries(core_buf_t *text, const page_shape *shape, size_t list, size_t count) {
    for (size_t index = 0; index < count; index++) {
        sfull_put_head(text, HEADS[list]);
        sfull_put_name(text, shape, list, index);
        if (list == SET_LIST) {
            sfull_put_name(text, shape, list, 0);
            sfull_put_value(text, shape);
        } else {
            core_buf_put_str(text, core_str_from_cstr(" third"));
        }
    }
}

static void sfull_put_list(core_buf_t *text, const page_shape *shape, size_t list, size_t count) {
    if (list >= SET_LIST) {
        sfull_put_entries(text, shape, list, count);
        return;
    }
    sfull_put_names(text, shape, list, count);
}

static core_str_t sfull_one_list(size_t list, size_t count) {
    core_buf_t text;
    (void)core_buf_init(&text, g_text, sizeof g_text);
    sfull_put_list(&text, &SHORT_PAGE, list, count);
    return core_buf_str(&text);
}

static core_str_t sfull_full_page(const page_shape *shape) {
    core_buf_t text;
    (void)core_buf_init(&text, g_text, sizeof g_text);
    sfull_put_head(&text, "title ");
    core_buf_put_str(&text, core_str_from_cstr(shape->title));
    for (size_t list = 0; list < LISTS; list++) sfull_put_list(&text, shape, list, MOST[list]);
    return core_buf_str(&text);
}

static bool sfull_page_reads(core_str_t text, size_t sheet_max) {
    memset(g_room, '#', sizeof g_room);
    (void)core_buf_init(&g_sheet.kept, g_room, ROOM_BYTES);
    return screensheet_read(&g_sheet, text, sheet_max);
}

static bool sfull_guard_untouched(void) {
    for (size_t index = ROOM_BYTES; index < sizeof g_room; index++) {
        if (g_room[index] != '#') return false;
    }
    return true;
}

static uint8_t *sfull_count_of(size_t list) {
    uint8_t *const counts[LISTS] = {&g_sheet.order_count, &g_sheet.closed_count, &g_sheet.added_count, &g_sheet.set_count,
                                    &g_sheet.size_count};
    return counts[list];
}

static bool sfull_refused_whole(size_t sheet_max, size_t room) {
    core_buf_t written;
    if (!core_buf_init(&written, g_out, room)) return false;
    core_buf_put_char(&written, '>');
    bool refused = !screensheet_write(&g_sheet, sheet_max, &written);
    return refused && core_str_eq(core_buf_str(&written), core_str_from_cstr(">"));
}

static void t_a_full_list_is_read_and_written(ctest_t *test) {
    core_buf_t written;
    for (size_t list = 0; list < LISTS; list++) {
        core_str_t text = sfull_one_list(list, MOST[list]);
        CHECK(test, sfull_page_reads(text, EVENT_MAX));
        CHECK_EQ_U64(test, *sfull_count_of(list), MOST[list]);
        CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
        CHECK(test, screensheet_write(&g_sheet, EVENT_MAX, &written) && core_str_eq(core_buf_str(&written), text));
    }
}

static void t_one_entry_more_is_not_read(ctest_t *test) {
    for (size_t list = 0; list < LISTS; list++) {
        CHECK(test, !sfull_page_reads(sfull_one_list(list, MOST[list] + 1), EVENT_MAX));
        CHECK_EQ_U64(test, *sfull_count_of(list), 0);
    }
}

static void t_a_count_over_the_edge_is_not_written(ctest_t *test) {
    for (size_t list = 0; list < LISTS; list++) {
        CHECK(test, sfull_page_reads(sfull_one_list(list, MOST[list]), EVENT_MAX));
        *sfull_count_of(list) = (uint8_t)((MOST[list] + 1) & UINT8_MAX);
        CHECK(test, sfull_refused_whole(EVENT_MAX, sizeof g_out));
    }
}

static void t_the_longest_full_page_fits_neither_sheet_and_is_refused_whole(ctest_t *test) {
    core_str_t text = sfull_full_page(&LONG_PAGE);
    CHECK_EQ_U64(test, text.len, LONG_PAGE.bytes);
    CHECK(test, !sfull_page_reads(text, CLUB_MAX));
    CHECK(test, !sfull_page_reads(text, EVENT_MAX));
    CHECK_EQ_U64(test, g_sheet.order_count, 0);
    CHECK(test, sfull_guard_untouched());
    CHECK(test, sfull_page_reads(text, TEXT_BYTES));
    CHECK(test, sfull_refused_whole(CLUB_MAX, sizeof g_out));
    CHECK(test, sfull_refused_whole(EVENT_MAX, sizeof g_out));
    CHECK(test, sfull_refused_whole(TEXT_BYTES, CLUB_MAX));
}

static void t_a_full_page_of_8_letter_names_fits_an_event_only(ctest_t *test) {
    core_buf_t written;
    core_str_t text = sfull_full_page(&SHORT_PAGE);
    CHECK_EQ_U64(test, text.len, SHORT_PAGE.bytes);
    CHECK(test, !sfull_page_reads(text, CLUB_MAX));
    CHECK(test, sfull_page_reads(text, EVENT_MAX));
    CHECK(test, sfull_refused_whole(CLUB_MAX, sizeof g_out));
    CHECK(test, core_buf_init(&written, g_out, sizeof g_out));
    CHECK(test, screensheet_write(&g_sheet, EVENT_MAX, &written) && core_str_eq(core_buf_str(&written), text));
    CHECK(test, sfull_guard_untouched());
}

CTEST_SUITE("screensheet_full",
    { "a_full_list_is_read_and_written", t_a_full_list_is_read_and_written },
    { "one_entry_more_is_not_read", t_one_entry_more_is_not_read },
    { "a_count_over_the_edge_is_not_written", t_a_count_over_the_edge_is_not_written },
    { "the_longest_full_page_fits_neither_sheet_and_is_refused_whole", t_the_longest_full_page_fits_neither_sheet_and_is_refused_whole },
    { "a_full_page_of_8_letter_names_fits_an_event_only", t_a_full_page_of_8_letter_names_fits_an_event_only })
