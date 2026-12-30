#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/appwire/tests/appwire_kit.h"

enum { POISON = 0x5A, HEAD = 6, ONE_USER = 7, WORST_FOUND = 1193 };

_Static_assert(APPWIRE_SAY_BYTES == A2UI_MAX_INBOUND_LINE, "a message to the app is as long as the screen allows");
_Static_assert(APPWIRE_OUT_BYTES == A2UI_MAX_OUTBOUND_LINE, "a message from the app is as long as the screen allows");

static char made_room[APPWIRE_KIT_ROOM];
static char written_room[APPWIRE_KIT_ROOM];
static core_buf_t made;
static core_buf_t written;
static appwire_line line;

static appwire_reason reads(appwire_side side, core_str_t text) {
    memset(&line, POISON, sizeof line);
    return appwire_read(text, side, &line);
}

static bool writes(const appwire_line *record) {
    (void)core_buf_init(&written, written_room, sizeof written_room);
    return appwire_write(&written, record);
}

static void start(const char *text) {
    (void)core_buf_init(&made, made_room, sizeof made_room);
    core_buf_put_str(&made, core_str_from_cstr(text));
}

static void more(const char *text, char sign, uint32_t count) {
    core_buf_put_str(&made, core_str_from_cstr(text));
    for (uint32_t place = 0; place < count; place++) core_buf_put_char(&made, sign);
}

static appwire_reason reads_made(appwire_side side) {
    core_buf_put_char(&made, '\n');
    return reads(side, core_buf_str(&made));
}

static void t_every_line_is_written_and_read_back(ctest_t *test) {
    uint32_t kinds = 0;
    for (uint32_t place = 0; place < APPWIRE_KIT_EXAMPLES; place++) {
        const appwire_kit_example *example = &appwire_kit_examples[place];
        appwire_line record = appwire_kit_record(example);
        CHECK_EQ_U64(test, reads(example->side, core_str_from_cstr(example->line)), APPWIRE_FINE);
        CHECK(test, appwire_kit_same(&line, &record));
        CHECK(test, writes(&record));
        CHECK_EQ_STR(test, core_buf_cstr(&written), example->line);
        kinds |= 1u << example->kind;
    }
    CHECK_EQ_U64(test, kinds, (1u << APPWIRE_KINDS) - 2u);
}

static void t_the_two_sides_have_their_own_words(ctest_t *test) {
    appwire_line nothing = {0};
    for (uint32_t place = 0; place < APPWIRE_KIT_EXAMPLES; place++) {
        const appwire_kit_example *example = &appwire_kit_examples[place];
        appwire_side other = example->side == APPWIRE_TO_APP ? APPWIRE_FROM_APP : APPWIRE_TO_APP;
        CHECK_EQ_U64(test, reads(other, core_str_from_cstr(example->line)), APPWIRE_UNKNOWN_WORD);
        CHECK(test, appwire_kit_same(&line, &nothing));
    }
}

static void longest(ctest_t *test, appwire_side side, const char *head, uint32_t most) {
    appwire_line record = {.kind = side == APPWIRE_TO_APP ? APPWIRE_SAY : APPWIRE_OUT, .user = APPWIRE_USERS};
    start(head);
    more("", 'a', most);
    CHECK_EQ_U64(test, reads_made(side), APPWIRE_FINE);
    CHECK_EQ_U64(test, line.text.len, most);
    CHECK(test, writes(&line));
    CHECK_EQ_U64(test, core_buf_len(&written), HEAD + most + 1u);
    CHECK(test, core_str_eq(core_buf_str(&written), core_buf_str(&made)));
    start(head);
    more("", 'a', most + 1u);
    record.text = (core_str_t){made_room + HEAD, most + 1u};
    CHECK(test, !writes(&record));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
    CHECK_EQ_U64(test, reads_made(side), APPWIRE_TOO_LONG);
    CHECK(test, !core_buf_overflow(&made));
}

static void t_the_longest_message_fits_in_both_directions(ctest_t *test) {
    longest(test, APPWIRE_TO_APP, "say 4 ", APPWIRE_SAY_BYTES);
    longest(test, APPWIRE_FROM_APP, "out 4 ", APPWIRE_OUT_BYTES);
    CHECK_EQ_U64(test, APPWIRE_ORDER_BYTES, 16391);
    CHECK_EQ_U64(test, APPWIRE_ANSWER_BYTES, 65543);
}

static appwire_reason found(uint32_t word, uint32_t place, uint32_t text) {
    start("found ");
    more("", 'a', word);
    more(" ", 'b', place);
    more(" ", 'c', text);
    return reads_made(APPWIRE_FROM_APP);
}

static appwire_reason one_text(appwire_side side, const char *head, uint32_t count) {
    start(head);
    more("", 'd', count);
    return reads_made(side);
}

static void t_the_longest_words_and_texts_fit(ctest_t *test) {
    CHECK_EQ_U64(test, found(APPWIRE_WORD_BYTES, APPWIRE_WORD_BYTES, APPWIRE_TEXT_BYTES), APPWIRE_FINE);
    CHECK_EQ_U64(test, core_buf_len(&made), WORST_FOUND);
    CHECK_EQ_U64(test, line.word.len, APPWIRE_WORD_BYTES);
    CHECK_EQ_U64(test, line.place.len, APPWIRE_WORD_BYTES);
    CHECK_EQ_U64(test, line.text.len, APPWIRE_TEXT_BYTES);
    CHECK_EQ_U64(test, found(APPWIRE_WORD_BYTES + 1, 1, 1), APPWIRE_TOO_LONG);
    CHECK_EQ_U64(test, found(1, APPWIRE_WORD_BYTES + 1, 1), APPWIRE_TOO_LONG);
    CHECK_EQ_U64(test, found(1, 1, APPWIRE_TEXT_BYTES + 1), APPWIRE_TOO_LONG);
    CHECK_EQ_U64(test, one_text(APPWIRE_TO_APP, "load ", APPWIRE_TEXT_BYTES), APPWIRE_FINE);
    CHECK_EQ_U64(test, one_text(APPWIRE_TO_APP, "load ", APPWIRE_TEXT_BYTES + 1), APPWIRE_TOO_LONG);
    CHECK_EQ_U64(test, one_text(APPWIRE_FROM_APP, "stopped ", APPWIRE_TEXT_BYTES), APPWIRE_FINE);
    CHECK_EQ_U64(test, one_text(APPWIRE_FROM_APP, "stopped ", APPWIRE_TEXT_BYTES + 1), APPWIRE_TOO_LONG);
}

static void t_a_message_is_unchanged(ctest_t *test) {
    static const char *const messages[] = {" ", "a  b ", "a\177b", "zw\xC3\xB6lf"};
    for (uint32_t place = 0; place < sizeof messages / sizeof messages[0]; place++) {
        start("say 1 ");
        more(messages[place], ' ', 0);
        CHECK_EQ_U64(test, reads_made(APPWIRE_TO_APP), APPWIRE_FINE);
        CHECK(test, core_str_eq(line.text, core_str_from_cstr(messages[place])));
        CHECK(test, writes(&line));
        CHECK_EQ_STR(test, core_buf_cstr(&written), core_buf_cstr(&made));
    }
}

static void t_the_rest_of_a_line_keeps_all_its_spaces(ctest_t *test) {
    static const char *const heads[] = {"say 1 ", "out 1 ", "found a.r1 record.1 ", "stopped "};
    static const char *const rests[] = {" ", " x", "x ", "  x  y  "};
    for (uint32_t place = 0; place < 16u; place++) {
        const char *rest = rests[place % 4u];
        start(heads[place / 4u]);
        more(rest, ' ', 0);
        CHECK_EQ_U64(test, reads_made(place < 4u ? APPWIRE_TO_APP : APPWIRE_FROM_APP), APPWIRE_FINE);
        CHECK(test, core_str_eq(line.text, core_str_from_cstr(rest)));
        CHECK(test, writes(&line));
        CHECK_EQ_STR(test, core_buf_cstr(&written), core_buf_cstr(&made));
    }
}

static void t_the_edges_of_numbers(ctest_t *test) {
    static const char *const edges[] = {
        "open 0\n", "open 9007199254740991\n", "wait 0\n", "wait 86400000\n", "crash 1\n", "crash 9007199254740991\n",
        "wall 0\n", "wall 253402300799\n", "user 1\n", "user 4\n", "outside late 1 86400000\n", "outside late 1024 0\n",
    };
    for (uint32_t place = 0; place < sizeof edges / sizeof edges[0]; place++) {
        CHECK_EQ_U64(test, reads(APPWIRE_TO_APP, core_str_from_cstr(edges[place])), APPWIRE_FINE);
        CHECK(test, writes(&line));
        CHECK_EQ_STR(test, core_buf_cstr(&written), edges[place]);
    }
    CHECK_EQ_U64(test, reads(APPWIRE_TO_APP, core_str_from_cstr("open 9007199254740991\n")), APPWIRE_FINE);
    CHECK_EQ_U64(test, line.number, APPWIRE_NUMBER_MOST);
    CHECK_EQ_U64(test, reads(APPWIRE_TO_APP, core_str_from_cstr("wall 253402300799\n")), APPWIRE_FINE);
    CHECK_EQ_U64(test, line.number, APPWIRE_SECONDS_MOST);
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    appwire_line record = {.kind = APPWIRE_USER, .user = 1};
    (void)core_buf_init(&written, written_room, ONE_USER + 1);
    CHECK(test, appwire_write(&written, &record));
    CHECK_EQ_U64(test, core_buf_len(&written), ONE_USER);
    (void)core_buf_init(&written, written_room, ONE_USER);
    CHECK(test, !appwire_write(&written, &record));
    CHECK_EQ_U64(test, core_buf_len(&written), 0);
    core_buf_put_char(&written, 'x');
    CHECK_EQ_STR(test, core_buf_cstr(&written), "x");
    (void)core_buf_init(&written, written_room, ONE_USER + 1);
    core_buf_put_char(&written, 'x');
    CHECK(test, !appwire_write(&written, &record));
    CHECK_EQ_STR(test, core_buf_cstr(&written), "x");
    CHECK(test, !core_buf_overflow(&written));
}

static const appwire_line wrong_records[] = {
    {.kind = APPWIRE_NO_KIND},
    {.kind = APPWIRE_KINDS},
    {.kind = APPWIRE_USER},
    {.kind = APPWIRE_USER, .user = APPWIRE_USERS + 1},
    {.kind = APPWIRE_START, .number = 5},
    {.kind = APPWIRE_START, .user = 1},
    {.kind = APPWIRE_START, .count = 1},
    {.kind = APPWIRE_START, .unchecked = true},
    {.kind = APPWIRE_START, .word = {"a", 1}},
    {.kind = APPWIRE_START, .place = {"a", 1}},
    {.kind = APPWIRE_START, .text = {"a", 1}},
    {.kind = APPWIRE_SAY, .user = 1, .text = {"a\nend", 5}},
    {.kind = APPWIRE_SAY, .user = 1, .text = {NULL, 3}},
    {.kind = APPWIRE_SAY, .user = 1},
    {.kind = APPWIRE_FOUND, .word = {"a", 1}, .text = {"a", 1}},
    {.kind = APPWIRE_SEEN, .word = {"Late", 4}},
    {.kind = APPWIRE_JUDGED, .word = {"a", 1}, .number = 3, .unchecked = true},
};

static void t_what_cannot_be_read_back_is_not_written(ctest_t *test) {
    for (uint32_t place = 0; place < sizeof wrong_records / sizeof wrong_records[0]; place++) {
        CHECK(test, !writes(&wrong_records[place]));
        CHECK(test, core_buf_len(&written) == 0 && !core_buf_overflow(&written));
    }
}

CTEST_SUITE("appwire_lines",
            {"every_line_is_written_and_read_back", t_every_line_is_written_and_read_back},
            {"the_two_sides_have_their_own_words", t_the_two_sides_have_their_own_words},
            {"the_longest_message_fits_in_both_directions", t_the_longest_message_fits_in_both_directions},
            {"the_longest_words_and_texts_fit", t_the_longest_words_and_texts_fit},
            {"a_message_is_unchanged", t_a_message_is_unchanged},
            {"the_rest_of_a_line_keeps_all_its_spaces", t_the_rest_of_a_line_keeps_all_its_spaces},
            {"the_edges_of_numbers", t_the_edges_of_numbers},
            {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was},
            {"what_cannot_be_read_back_is_not_written", t_what_cannot_be_read_back_is_not_written})
