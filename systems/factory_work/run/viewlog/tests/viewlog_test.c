#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/viewlog/viewlog.h"

enum { OUT_BYTES = 4096, KEY = 5, OTHER = 6, FIRST = 7, GUARD = 0x5A, TURNS_MAX = 8 };

static const char HEAD[] = "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\",\"lines\":[";
static const char CLEAR_HEAD[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\",\"clear\":true,\"lines\":[";
static const char TAIL[] = "]}}\n";
static const char THREE[] = "one\ntwo\nthree\n";
static const char THREE_SENT[] = "\"one\",\"two\",\"three\"";

static char out_room[OUT_BYTES];
static char joined[OUT_BYTES];
static uint32_t out_len;

static viewlog_text lines_of(const char *text, uint32_t count) {
    return (viewlog_text){.key = KEY, .first = FIRST, .end = FIRST + count, .text = text, .bytes = strlen(text) & UINT32_MAX};
}

static viewlog_said append(const viewlog_text *lines, viewlog_cursor *cursor, uint32_t cap, uint32_t room) {
    viewlog_out sink = {.bytes = out_room, .cap = cap, .room = room, .len = OUT_BYTES};
    viewlog_said said;
    memset(out_room, GUARD, sizeof out_room);
    said = viewlog_append(lines, cursor, &sink);
    out_len = sink.len;
    return said;
}

static bool sent(const char *head, const char *want) {
    core_str_t all = {.ptr = out_room, .len = out_len};
    size_t start = strlen(head);
    size_t fixed = start + sizeof TAIL - 1u;
    if (out_len != fixed + strlen(want) || !core_str_starts_with(all, core_str_from_cstr(head))) return false;
    return memcmp(out_room + start, want, strlen(want)) == 0 && memcmp(out_room + out_len - sizeof TAIL + 1u, TAIL, sizeof TAIL - 1u) == 0;
}

static bool join(core_buf_t *into) {
    size_t start = sizeof HEAD - 1u;
    if (out_len < start + sizeof TAIL - 1u || memcmp(out_room, HEAD, start) != 0) return false;
    if (core_buf_len(into) > 0u) core_buf_put_char(into, ',');
    core_buf_put(into, out_room + start, out_len - start - sizeof TAIL + 1u);
    return true;
}

static viewlog_said limited(viewlog_cursor *cursor, uint32_t cap, uint32_t room) {
    const viewlog_text lines = lines_of(THREE, 3);
    viewlog_said said = append(&lines, cursor, cap, room);
    return cap < OUT_BYTES && out_room[cap] != GUARD ? VIEWLOG_SAID_NONE : said;
}

static void check_limits(ctest_t *test, uint32_t cap, uint32_t room, uint32_t most) {
    viewlog_said said = VIEWLOG_SAID_UNIT;
    viewlog_cursor cursor = {.key = 0};
    core_buf_t whole;
    (void)core_buf_init(&whole, joined, sizeof joined);
    for (uint32_t turn = 0; turn < TURNS_MAX && said == VIEWLOG_SAID_UNIT; turn++) {
        said = limited(&cursor, cap, room);
        CHECK(test, out_len <= most && (said == VIEWLOG_SAID_UNIT ? join(&whole) : out_len == 0u));
    }
    if (said == VIEWLOG_SAID_NONE) CHECK_EQ_STR(test, core_buf_cstr(&whole), THREE_SENT);
    else CHECK(test, said == VIEWLOG_SAID_ROOM && strlen(THREE_SENT) > core_buf_len(&whole));
}

static void t_every_room_gives_whole_lines_or_says_so(ctest_t *test) {
    uint32_t full = (sizeof HEAD + sizeof THREE_SENT + sizeof TAIL) & UINT32_MAX;
    for (uint32_t most = 1; most <= full; most++) {
        check_limits(test, OUT_BYTES, most, most);
        check_limits(test, most + 1u, OUT_BYTES, most);
    }
}

static void t_a_message_may_fill_its_room(ctest_t *test) {
    const viewlog_text lines = lines_of(THREE, 3);
    uint32_t exact = (sizeof HEAD + sizeof THREE_SENT + sizeof TAIL - 3u) & UINT32_MAX;
    viewlog_cursor cursor = {.key = 0};
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, exact), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, THREE_SENT) && out_len == exact);
    viewlog_forget(&cursor);
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, exact - 1u), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, "\"one\",\"two\""));
    viewlog_forget(&cursor);
    CHECK_EQ_I64(test, append(&lines, &cursor, exact + 1u, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK_EQ_U64(test, out_len, exact);
}

static void t_a_client_gets_only_what_it_has_not_seen(ctest_t *test) {
    const viewlog_text lines = lines_of(THREE, 3);
    viewlog_cursor cursor = {.key = KEY, .sent_end = FIRST + 2u, .dirty = 1};
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, "\"three\"") && cursor.sent_end == FIRST + 3u);
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_NONE);
    cursor.sent_end = 1;
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, THREE_SENT));
}

static void t_a_text_may_end_without_a_break(ctest_t *test) {
    viewlog_text lines = lines_of("one\ntwo+more", 2);
    viewlog_cursor cursor = {.key = 0};
    lines.bytes = sizeof "one\ntwo" - 1u;
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, "\"one\",\"two\"") && cursor.sent_end == FIRST + 2u);
}

static void t_another_text_clears_only_what_was_shown(ctest_t *test) {
    viewlog_text lines = lines_of("one\n", 1);
    viewlog_cursor cursor = {.key = 0};
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK_EQ_U64(test, cursor.dirty, 1u);
    lines = (viewlog_text){.key = OTHER, .text = ""};
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(CLEAR_HEAD, "") && cursor.dirty == 0u && cursor.key == OTHER);
    lines.key = KEY;
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_NONE);
    CHECK(test, cursor.key == KEY && cursor.dirty == 0u);
    lines = lines_of("one\n", 1);
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, "\"one\""));
}

static uint32_t pieces_of(const char *line, uint32_t *longest) {
    const viewlog_text lines = lines_of(line, 1);
    viewlog_cursor cursor = {.key = 0};
    uint32_t pieces = 0;
    uint32_t from = sizeof HEAD - 1u;
    *longest = 0;
    if (append(&lines, &cursor, OUT_BYTES, OUT_BYTES) != VIEWLOG_SAID_UNIT) return 0;
    for (uint32_t place = from + 1u; place < out_len; place++) {
        if (out_room[place] != '"') continue;
        if (place - from - 1u > *longest) *longest = place - from - 1u;
        pieces++;
        from = place + 2u;
        place = from;
    }
    return pieces;
}

static void t_a_long_line_is_cut_between_letters(ctest_t *test) {
    static char line[2 * VIEWLOG_PIECE_MAX + 2];
    uint32_t longest = 0;
    memset(line, 'w', VIEWLOG_PIECE_MAX);
    CHECK(test, pieces_of(line, &longest) == 1u && longest == VIEWLOG_PIECE_MAX);
    line[VIEWLOG_PIECE_MAX] = 'w';
    CHECK(test, pieces_of(line, &longest) == 2u && longest == VIEWLOG_PIECE_MAX);
    memcpy(line + VIEWLOG_PIECE_MAX - 1, "\xD0\x96", 2);
    CHECK(test, pieces_of(line, &longest) == 2u && longest == VIEWLOG_PIECE_MAX - 1u);
    CHECK(test, memcmp(out_room + out_len - sizeof TAIL - 3u, "\"\xD0\x96\"", 4u) == 0);
}

static void t_a_starred_word_stays_hidden_over_a_cut(ctest_t *test) {
    static char line[VIEWLOG_PIECE_MAX + 41];
    uint32_t longest = 0;
    memset(line, ' ', VIEWLOG_PIECE_MAX - 10);
    memcpy(line + VIEWLOG_PIECE_MAX - 10, "sk-abcdefghijklmnopqrstuv", 26);
    CHECK_EQ_U64(test, pieces_of(line, &longest), 2u);
    CHECK(test, memchr(out_room + sizeof HEAD, 'k', out_len - sizeof HEAD) == NULL);
    CHECK(test, memcmp(out_room + out_len - sizeof TAIL - 16u, "\"***************\"", 17u) == 0);
}

static void t_nothing_to_write_to_is_refused(ctest_t *test) {
    const viewlog_text lines = lines_of(THREE, 3);
    viewlog_cursor cursor = {.key = 0};
    viewlog_out sink = {.bytes = NULL, .cap = OUT_BYTES, .room = OUT_BYTES};
    CHECK_EQ_I64(test, viewlog_append(&lines, &cursor, &sink), VIEWLOG_SAID_NONE);
    CHECK_EQ_I64(test, append(&lines, &cursor, 0, OUT_BYTES), VIEWLOG_SAID_NONE);
    CHECK_EQ_I64(test, append(&lines, NULL, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_NONE);
    CHECK_EQ_I64(test, append(NULL, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_NONE);
    CHECK(test, cursor.key == 0u && cursor.sent_end == 0u);
}

static void t_counts_of_tokens_are_left_out(ctest_t *test) {
    static const char STEPS[] = "one\nstep done (stop): 12 tokens in, 3 out\ntwo\n";
    static const char QUIET[] = "one\nstep done (stop): 12 tokens in, 3 out\n";
    viewlog_text lines = lines_of(STEPS, 3u);
    viewlog_cursor cursor = {.key = 0};
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, "\"one\",\"two\"") && cursor.sent_end == FIRST + 3u);
    lines.plain = true;
    viewlog_forget(&cursor);
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_UNIT);
    CHECK(test, sent(HEAD, "\"one\",\"step done (stop): 12 tokens in, 3 out\",\"two\""));
    lines = lines_of(QUIET, 2u);
    cursor = (viewlog_cursor){.key = KEY, .sent_end = FIRST + 1u, .dirty = 1};
    CHECK_EQ_I64(test, append(&lines, &cursor, OUT_BYTES, OUT_BYTES), VIEWLOG_SAID_NONE);
    CHECK(test, out_len == 0u && cursor.sent_end == FIRST + 2u && cursor.dirty == 1u);
}

CTEST_SUITE("viewlog",
            {"counts_of_tokens_are_left_out", t_counts_of_tokens_are_left_out},
            {"every_room_gives_whole_lines_or_says_so", t_every_room_gives_whole_lines_or_says_so},
            {"a_message_may_fill_its_room", t_a_message_may_fill_its_room},
            {"a_client_gets_only_what_it_has_not_seen", t_a_client_gets_only_what_it_has_not_seen},
            {"a_text_may_end_without_a_break", t_a_text_may_end_without_a_break},
            {"another_text_clears_only_what_was_shown", t_another_text_clears_only_what_was_shown},
            {"a_long_line_is_cut_between_letters", t_a_long_line_is_cut_between_letters},
            {"a_starred_word_stays_hidden_over_a_cut", t_a_starred_word_stays_hidden_over_a_cut},
            {"nothing_to_write_to_is_refused", t_nothing_to_write_to_is_refused})
