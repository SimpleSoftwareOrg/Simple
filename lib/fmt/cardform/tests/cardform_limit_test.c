#include "ctest/ctest.h"
#include "lib/fmt/cardform/tests/cardform_kit.h"

typedef struct many {
    const char *head;
    const char *line;
    uint32_t count;
    const char *tail;
} many;

static cardform answer;
static cardform_refusal why;
static cardform_kit_text made;

static void put(many what) {
    (void)cardform_kit_behind(&made, what.head);
    (void)cardform_kit_repeat(&made, what.line, what.count);
    (void)cardform_kit_repeat(&made, what.tail, 1);
}

static void reads(ctest_t *test, many what) {
    put(what);
    CHECK(test, cardform_read(core_buf_str(&made.buf), &answer, &why));
    CHECK_EQ_U64(test, why.reason, CARDFORM_OK);
}

static void refuses_made(ctest_t *test, cardform_refusal wanted) {
    CHECK(test, !cardform_read(core_buf_str(&made.buf), &answer, &why));
    CHECK_EQ_U64(test, why.reason, wanted.reason);
    CHECK_EQ_U64(test, why.line, wanted.line);
    CHECK_EQ_U64(test, why.column, wanted.column);
    CHECK_EQ_STR(test, why.expected, wanted.expected);
}

static void refuses(ctest_t *test, many what, cardform_refusal wanted) {
    put(what);
    refuses_made(test, wanted);
}

static void t_six_cards_and_seven(ctest_t *test) {
    reads(test, (many){"", "card question\nask 1\n", 6, ""});
    CHECK_EQ_U64(test, answer.count, 6);
    refuses(test, (many){"", "card question\nask 1\n", 7, ""}, (cardform_refusal){CARDFORM_TOO_MANY, 15, 1, "at most 6 cards"});
}

static void t_sixteen_kib_and_one_byte(ctest_t *test) {
    CHECK_EQ_U64(test, cardform_kit_full(&made, 136).len, 16384);
    CHECK(test, cardform_read(core_buf_str(&made.buf), &answer, &why));
    CHECK(test, answer.count == 2 && answer.cards[0].count == 43 && answer.cards[1].count == 10);
    CHECK_EQ_U64(test, cardform_kit_full(&made, 137).len, 16385);
    refuses_made(test, (cardform_refusal){CARDFORM_BAD_SIZE, 0, 0, "1 to 16384 bytes"});
}

static void put_words(uint32_t count) {
    (void)core_buf_init(&made.buf, made.room, sizeof made.room);
    (void)cardform_kit_repeat(&made, "answer 1\n", 1);
    (void)cardform_kit_repeat(&made, "a", count);
    (void)cardform_kit_repeat(&made, "\n", 1);
}

static void t_words_of_4096_bytes(ctest_t *test) {
    put_words(4096);
    CHECK(test, cardform_read(core_buf_str(&made.buf), &answer, &why));
    CHECK_EQ_U64(test, answer.words.len, 4096);
    put_words(4097);
    refuses_made(test, (cardform_refusal){CARDFORM_LONG_WORDS, 2, 1, "at most 4096 bytes of words"});
}

static void t_rows_and_lines(ctest_t *test) {
    static const char rows[] = "1 to 10 times row";
    static const char lines[] = "1 to 5 times line";
    refuses(test, (many){"card list\ntitle a\n", "row 1 a\n", 0, ""}, (cardform_refusal){CARDFORM_MISSING, 5, 1, rows});
    reads(test, (many){"card list\ntitle a\n", "row 1 a\n", 10, ""});
    refuses(test, (many){"card list\ntitle a\n", "row 1 a\n", 11, ""}, (cardform_refusal){CARDFORM_TOO_MANY, 15, 1, rows});
    refuses(test, (many){"card request\n", "line a\n", 0, "ask 1\n"}, (cardform_refusal){CARDFORM_MISSING, 5, 1, lines});
    reads(test, (many){"card request\n", "line a\n", 5, "ask 1\n"});
    refuses(test, (many){"card request\n", "line a\n", 6, "ask 1\n"}, (cardform_refusal){CARDFORM_TOO_MANY, 9, 1, lines});
}

static void t_points_and_changed_lines(ctest_t *test) {
    static const char figure[] = "card figure\nname a\nvalue 1\nunit a\ntime 2026-12-23T23:00Z\nsource 1\n";
    static const char difference[] = "card difference\nbefore a\nafter b\nchange 1\n";
    static const char changed[] = "1 to 40 times same, minus or plus";
    reads(test, (many){figure, "point 1\n", 0, ""});
    reads(test, (many){figure, "point 1\n", 24, ""});
    refuses(test, (many){figure, "point 1\n", 25, ""}, (cardform_refusal){CARDFORM_TOO_MANY, 33, 1, "at most 24 times point"});
    refuses(test, (many){difference, "same\n", 0, ""}, (cardform_refusal){CARDFORM_MISSING, 7, 1, changed});
    reads(test, (many){difference, "same\n", 40, ""});
    refuses(test, (many){difference, "same\n", 41, ""}, (cardform_refusal){CARDFORM_TOO_MANY, 47, 1, changed});
    refuses(test, (many){difference, "same\nminus\n", 20, "plus\n"}, (cardform_refusal){CARDFORM_TOO_MANY, 47, 1, changed});
}

static void t_four_and_five_answers(ctest_t *test) {
    static const char either[] = "one ask, or 2 to 4 times answer";
    refuses(test, (many){"card question\n", "answer a\n", 0, ""}, (cardform_refusal){CARDFORM_MISSING, 4, 1, either});
    refuses(test, (many){"card question\n", "answer a\n", 1, ""}, (cardform_refusal){CARDFORM_MISSING, 5, 1, either});
    reads(test, (many){"card question\n", "answer a\n", 2, ""});
    reads(test, (many){"card question\n", "answer a\n", 4, ""});
    refuses(test, (many){"card question\n", "answer a\n", 5, ""}, (cardform_refusal){CARDFORM_TOO_MANY, 8, 1, either});
    refuses(test, (many){"card question\n", "ask 1\n", 1, "answer a\n"}, (cardform_refusal){CARDFORM_TOO_MANY, 5, 1, either});
    refuses(test, (many){"card question\n", "answer a\n", 1, "ask 1\n"}, (cardform_refusal){CARDFORM_TOO_MANY, 5, 1, either});
    refuses(test, (many){"card question\n", "ask 1\n", 2, ""}, (cardform_refusal){CARDFORM_TOO_MANY, 5, 1, either});
}

static void t_a_text_of_256_bytes(ctest_t *test) {
    static const char title[] = "title WORDS or title quote NUMBER";
    static const char same[] = "same TEXT, same quote NUMBER or same alone";
    static const char difference[] = "card difference\nbefore a\nafter b\nchange 1\nsame ";
    reads(test, (many){"card list\ntitle ", "a", 256, "\nrow 1 a\n"});
    CHECK_EQ_U64(test, answer.cards[0].lines[0].text.len, 256);
    refuses(test, (many){"card list\ntitle ", "a", 257, "\nrow 1 a\n"}, (cardform_refusal){CARDFORM_LONG_TEXT, 4, 263, title});
    reads(test, (many){difference, "a", 256, "\n"});
    refuses(test, (many){difference, "a", 257, "\n"}, (cardform_refusal){CARDFORM_LONG_TEXT, 7, 262, same});
}

CTEST_SUITE("cardform_limit",
            {"six_cards_and_seven", t_six_cards_and_seven},
            {"sixteen_kib_and_one_byte", t_sixteen_kib_and_one_byte},
            {"words_of_4096_bytes", t_words_of_4096_bytes},
            {"rows_and_lines", t_rows_and_lines},
            {"points_and_changed_lines", t_points_and_changed_lines},
            {"four_and_five_answers", t_four_and_five_answers},
            {"a_text_of_256_bytes", t_a_text_of_256_bytes})
