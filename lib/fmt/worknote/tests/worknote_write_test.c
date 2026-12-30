#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/worknote/tests/worknote_kit.h"

typedef struct note_and_claim {
    worknote note;
    worknote_claim behind;
} note_and_claim;

static note_and_claim followed;
static worknote_reader reader;
static worknote note;
static worknote again;
static kit_text file;
static kit_text written;

static void add(const char *piece, uint32_t times) {
    for (uint32_t count = 0; count < times; count++) core_buf_put_str(&file.buf, core_str_from_cstr(piece));
}

static void start(void) {
    (void)core_buf_init(&file.buf, file.room, sizeof file.room);
}

static bool reads(core_str_t text) {
    return worknote_read(&reader, text, &note).fault == WORKNOTE_GOOD;
}

static bool comes_back(size_t length) {
    (void)core_buf_init(&written.buf, written.room, WORKNOTE_TEXT_MOST);
    if (!worknote_write(&note, &written.buf) || core_buf_len(&written.buf) != length) return false;
    return worknote_kit_parse(core_buf_str(&written.buf), &again) && memcmp(&note, &again, sizeof note) == 0;
}

static void t_a_note_becomes_plain_text(ctest_t *test) {
    CHECK(test, reads(worknote_kit_note()));
    CHECK(test, comes_back(383));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf),
                 "What\n The queue keeps its order after a restart.\n"
                 "Why\n Two workers took the same item.\n The last number was kept in memory only.\n"
                 "Rejected\n A lock file: it stays behind after a crash.\n"
                 "Rejected\n Sorting by time: two items can have the same time.\n"
                 "Claim\n An item can be taken twice.\n"
                 "Quote\n the last number is read once at the start\n"
                 "Source\n lib/queue/README.md@0123456789abcdef\n"
                 "Place\n 120\n");
}

static void t_the_largest_note_comes_back(ctest_t *test) {
    start();
    add("{\"what\":\"", 1);
    add("x", 1000);
    add("\",\"why\":\"", 1);
    add("x", 1000);
    add("\",\"rejected\":[", 1);
    for (uint32_t index = 0; index < 6u; index++) {
        add(index == 0 ? "\"" : ",\"", 1);
        add("x", 300);
        add("\"", 1);
    }
    add("],\"claims\":[", 1);
    for (uint32_t index = 0; index < 3u; index++) {
        add(index == 0 ? "{\"says\":\"" : ",{\"says\":\"", 1);
        add("x", 300);
        add("\",\"quote\":\"", 1);
        add("x", 300);
        add("\",\"source\":\"", 1);
        add("x", 283);
        add("@0123456789abcdef\",\"place\":4294967295}", 1);
    }
    add("]}", 1);
    CHECK_EQ_U64(test, core_buf_len(&file.buf), 6724);
    CHECK(test, reads(core_buf_str(&file.buf)));
    CHECK(test, note.rejected_count == 6 && note.claim_count == 3);
    CHECK(test, comes_back(6708));
}

static void t_many_line_ends_fit_and_come_back(ctest_t *test) {
    start();
    add("{\"what\":\"x", 1);
    add("\\n", 999);
    add("\",\"why\":\"x", 1);
    add("\\n", 999);
    add("\",\"rejected\":[", 1);
    for (uint32_t index = 0; index < 6u; index++) {
        add(index == 0 ? "\"x" : ",\"x", 1);
        add("\\n", 299);
        add("\"", 1);
    }
    add("]}", 1);
    CHECK(test, reads(core_buf_str(&file.buf)));
    CHECK(test, comes_back(7671));
}

static void t_a_text_cannot_look_like_a_heading(ctest_t *test) {
    CHECK(test, reads(core_str_from_cstr("{\"what\":\"a\\nWhy\\n b\",\"why\":\"c\"}")));
    CHECK(test, comes_back(24));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "What\n a\n Why\n  b\nWhy\n c\n");
}

static void t_a_full_buffer_is_left_as_it_was(ctest_t *test) {
    CHECK(test, reads(worknote_kit_note()));
    (void)core_buf_init(&written.buf, written.room, 384);
    core_buf_put_str(&written.buf, core_str_from_cstr("ab"));
    CHECK(test, !worknote_write(&note, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "ab");
    CHECK(test, core_buf_len(&written.buf) == 2 && !core_buf_overflow(&written.buf));
    (void)core_buf_init(&written.buf, written.room, 384);
    CHECK(test, worknote_write(&note, &written.buf));
    CHECK_EQ_U64(test, core_buf_len(&written.buf), 383);
}

static bool left_alone(const worknote *form) {
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    return !worknote_write(form, &written.buf) && core_buf_len(&written.buf) == 0;
}

static void t_an_empty_note_is_not_written(ctest_t *test) {
    memset(&note, 0, sizeof note);
    CHECK(test, left_alone(&note));
    CHECK(test, reads(worknote_kit_note()));
    note.claims[0].quote.length = 301;
    CHECK(test, left_alone(&note));
}

static void t_counts_above_the_limit_are_not_written(ctest_t *test) {
    CHECK(test, reads(worknote_kit_note()));
    for (uint32_t index = 1; index < 6u; index++) note.rejected[index] = note.rejected[0];
    for (uint32_t index = 1; index < 3u; index++) note.claims[index] = note.claims[0];
    followed.note = note;
    followed.behind = note.claims[0];
    followed.note.rejected_count = 7;
    CHECK(test, left_alone(&followed.note));
    followed.note.rejected_count = 6;
    followed.note.claim_count = 4;
    CHECK(test, left_alone(&followed.note));
    followed.note.claim_count = 3;
    CHECK(test, !left_alone(&followed.note));
}

static void t_the_example_in_the_brief_is_a_note(ctest_t *test) {
    core_str_t rest = core_str_from_cstr(worknote_ask());
    core_str_t line = {0};
    uint32_t lines = 0;
    CHECK(test, core_str_find(rest, core_str_from_cstr("note.json")) < core_str_find(rest, core_str_from_cstr("\n")));
    while (rest.len > 0 && core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) lines++;
    CHECK_EQ_U64(test, lines, 6);
    CHECK(test, reads(line));
    CHECK(test, note.rejected_count == 1 && note.claim_count == 1);
    CHECK_EQ_U64(test, note.claims[0].place, 0);
}

CTEST_SUITE("worknote_write", {"a_note_becomes_plain_text", t_a_note_becomes_plain_text},
            {"the_largest_note_comes_back", t_the_largest_note_comes_back},
            {"many_line_ends_fit_and_come_back", t_many_line_ends_fit_and_come_back},
            {"a_text_cannot_look_like_a_heading", t_a_text_cannot_look_like_a_heading},
            {"a_full_buffer_is_left_as_it_was", t_a_full_buffer_is_left_as_it_was},
            {"an_empty_note_is_not_written", t_an_empty_note_is_not_written},
            {"counts_above_the_limit_are_not_written", t_counts_above_the_limit_are_not_written},
            {"the_example_in_the_brief_is_a_note", t_the_example_in_the_brief_is_a_note})
