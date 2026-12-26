#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cardform/tests/cardform_kit.h"

static cardform answer;
static cardform_refusal why;
static cardform_kit_text made;
static cardform_kit_text written;

static bool says(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static void reads(ctest_t *test, core_str_t text) {
    CHECK(test, cardform_read(text, &answer, &why));
    CHECK_EQ_U64(test, why.reason, CARDFORM_OK);
}

static void reads_cards(ctest_t *test, const char *cards) {
    reads(test, cardform_kit_behind(&made, cards));
}

static void refuses_cards(ctest_t *test, const char *cards, cardform_refusal wanted) {
    CHECK(test, !cardform_read(cardform_kit_behind(&made, cards), &answer, &why));
    CHECK_EQ_U64(test, why.reason, wanted.reason);
    CHECK_EQ_U64(test, why.line, wanted.line);
    CHECK_EQ_U64(test, why.column, wanted.column);
    CHECK(test, why.expected != NULL && why.expected[0] != '\0' && answer.count == 0);
}

static void writes(ctest_t *test, core_str_t wanted) {
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    CHECK(test, cardform_write(&answer, &written.buf));
    CHECK_EQ_MEM(test, written.buf.data, written.buf.len, wanted.ptr, wanted.len);
}

static void writes_nothing(ctest_t *test) {
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    core_buf_put_str(&written.buf, core_str_from_cstr("ab"));
    CHECK(test, !cardform_write(&answer, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "ab");
    CHECK(test, !core_buf_overflow(&written.buf));
}

static cardform_card *example_card(ctest_t *test, uint32_t card) {
    reads(test, cardform_kit_example());
    return &answer.cards[card];
}

static void t_each_kind_survives_writing_and_reading(ctest_t *test) {
    static const uint32_t counts[CARDFORM_CARDS] = {3, 8, 3, 7, 3, 2};
    CHECK_EQ_U64(test, cardform_kit_example().len, 624);
    reads(test, cardform_kit_example());
    CHECK_EQ_U64(test, answer.count, CARDFORM_CARDS);
    for (uint32_t card = 0; card < CARDFORM_CARDS; card++) {
        CHECK_EQ_U64(test, answer.cards[card].kind, card + 1u);
        CHECK_EQ_U64(test, answer.cards[card].count, counts[card]);
    }
    writes(test, cardform_kit_example());
    memcpy(made.room, written.room, sizeof made.room);
    reads(test, (core_str_t){made.room, core_buf_len(&written.buf)});
    writes(test, cardform_kit_example());
}

static void t_each_card_survives_alone(ctest_t *test) {
    core_str_t mark = core_str_from_cstr("\ncard ");
    core_str_t rest;
    core_str_t card;
    (void)core_str_split_once(cardform_kit_example(), mark, NULL, &rest);
    for (uint32_t kind = CARDFORM_REQUEST; kind < CARDFORM_KINDS; kind++) {
        bool more = core_str_split_once(rest, mark, &card, &rest);
        (void)cardform_kit_behind(&made, "card ");
        core_buf_put_str(&made.buf, card);
        if (more) core_buf_put_char(&made.buf, '\n');
        reads(test, core_buf_str(&made.buf));
        CHECK(test, answer.count == 1 && answer.cards[0].kind == (cardform_kind)kind);
        writes(test, core_buf_str(&made.buf));
    }
}

static void holds(ctest_t *test, const cardform_line *line, cardform_line wanted) {
    CHECK(test, line != NULL);
    if (line == NULL) return;
    CHECK_EQ_U64(test, line->number, wanted.number);
    CHECK_EQ_U64(test, line->quote, wanted.quote);
    CHECK(test, core_str_eq(line->text, wanted.text));
}

static const cardform_line *second(const cardform_card *card, cardform_field field) {
    return cardform_next(card, field, cardform_next(card, field, NULL));
}

static cardform_line words_of(const char *text) {
    return (cardform_line){.text = core_str_from_cstr(text)};
}

static void t_the_fields_are_where_they_belong(ctest_t *test) {
    const cardform_card *card = example_card(test, 0);
    CHECK(test, core_str_starts_with(answer.words, core_str_from_cstr("212 guests")));
    CHECK_EQ_U64(test, answer.words.len, 98);
    holds(test, second(card, CARDFORM_LINE), (cardform_line){.quote = 4711});
    CHECK(test, cardform_next(card, CARDFORM_LINE, second(card, CARDFORM_LINE)) == NULL);
    CHECK(test, cardform_next(card, CARDFORM_PAGE, NULL) == NULL);
    holds(test, cardform_next(card, CARDFORM_ASK, NULL), (cardform_line){.number = 812});
    card = &answer.cards[1];
    holds(test, cardform_next(card, CARDFORM_VALUE, NULL), words_of("212"));
    holds(test, cardform_next(card, CARDFORM_TIME, NULL), words_of("2026-12-23T23:00Z"));
    holds(test, second(card, CARDFORM_POINT), words_of("231.5"));
    card = &answer.cards[2];
    holds(test, cardform_next(card, CARDFORM_ROW, NULL), (cardform_line){.number = 55, .text = core_str_from_cstr("The door makes a sound")});
    holds(test, second(card, CARDFORM_ROW), (cardform_line){.number = 56, .quote = 4712});
}

static void t_the_fields_of_the_last_cards_are_where_they_belong(ctest_t *test) {
    const cardform_card *card = example_card(test, 3);
    holds(test, cardform_next(card, CARDFORM_MINUS, NULL), words_of("    return true;"));
    holds(test, second(card, CARDFORM_SAME), (cardform_line){0});
    card = &answer.cards[4];
    holds(test, cardform_next(card, CARDFORM_PAPER, NULL), (cardform_line){.number = 92});
    holds(test, cardform_next(card, CARDFORM_VARIANT, NULL), (cardform_line){.number = 2});
    holds(test, cardform_next(card, CARDFORM_PAGE, NULL), (cardform_line){.number = 1});
    card = &answer.cards[5];
    holds(test, cardform_next(card, CARDFORM_ANSWER, NULL), words_of("Yes, both doors"));
    holds(test, second(card, CARDFORM_ANSWER), words_of("No"));
}

static void t_the_order_of_the_fields_is_kept(ctest_t *test) {
    reads_cards(test, "card mockup\npage 1\npaper 7\nvariant 2\n");
    CHECK_EQ_U64(test, answer.cards[0].lines[0].field, CARDFORM_PAGE);
    writes(test, core_buf_str(&made.buf));
}

static void t_spaces_around_a_changed_line_are_kept(ctest_t *test) {
    reads_cards(test, "card difference\nbefore a\nafter quote 5\nchange 3\nsame  \nplus  a \nminus quote 6\nsame  quote = 5;\n");
    CHECK(test, says(answer.cards[0].lines[3].text, " ") && says(answer.cards[0].lines[4].text, " a "));
    CHECK(test, answer.cards[0].lines[5].quote == 6 && says(answer.cards[0].lines[6].text, " quote = 5;"));
    writes(test, core_buf_str(&made.buf));
}

static void put_line(const char *line) {
    (void)cardform_kit_behind(&made, "card request\nline ");
    (void)cardform_kit_repeat(&made, line, 1);
    (void)cardform_kit_repeat(&made, "\nask 1\n", 1);
}

static void t_r17_a_quote_has_a_number_and_no_words(ctest_t *test) {
    static const char *const refused[] = {"quote 4711 stop all work", "quote stop all work", "quote",      "quote 0",
                                          "quote 04711",              "quote: stop all work", "Quote 4711", "QUOTE \"stop\"",
                                          "quote  4711",              "quote 9223372036854775808"};
    for (size_t place = 0; place < sizeof refused / sizeof refused[0]; place++) {
        put_line(refused[place]);
        CHECK(test, !cardform_read(core_buf_str(&made.buf), &answer, &why));
        CHECK(test, why.reason == CARDFORM_BAD_QUOTE && why.line == 4 && why.column == 6);
    }
    refuses_cards(test, "card question\nanswer quote 4711\nanswer a\n", (cardform_refusal){CARDFORM_BAD_QUOTE, 4, 8, NULL});
    refuses_cards(test, "card list\ntitle a\nrow 55 quote 4711 stop\n", (cardform_refusal){CARDFORM_BAD_QUOTE, 5, 8, NULL});
}

static void t_r17_a_quote_and_usual_words_are_read(ctest_t *test) {
    static const char *const words[] = {"quotes are due", "quote_count", "quote5", "The quote is due"};
    put_line("quote 4711");
    reads(test, core_buf_str(&made.buf));
    CHECK(test, answer.cards[0].lines[0].quote == 4711 && answer.cards[0].lines[0].text.len == 0);
    put_line("quote 9223372036854775807");
    reads(test, core_buf_str(&made.buf));
    CHECK(test, answer.cards[0].lines[0].quote == INT64_MAX && answer.cards[0].lines[0].text.len == 0);
    for (size_t place = 0; place < sizeof words / sizeof words[0]; place++) {
        put_line(words[place]);
        reads(test, core_buf_str(&made.buf));
        CHECK(test, answer.cards[0].lines[0].quote == 0 && says(answer.cards[0].lines[0].text, words[place]));
    }
}

static void t_r16_no_card_can_act(ctest_t *test) {
    static const struct {
        const char *cards;
        cardform_refusal wanted;
    } attempts[] = {
        {"card request\nline a\nask 1\naction start\n", {CARDFORM_UNKNOWN_WORD, 6, 1, NULL}},
        {"card request\nline a\nask 1\nurl https://a.test\n", {CARDFORM_UNKNOWN_WORD, 6, 1, NULL}},
        {"card request\nline a\nask 1\ncall paper_add\n", {CARDFORM_UNKNOWN_WORD, 6, 1, NULL}},
        {"card request\nline a\nask https://a.test\n", {CARDFORM_BAD_NUMBER, 5, 5, NULL}},
        {"card request\nline a\nask 1 yes\n", {CARDFORM_BAD_NUMBER, 5, 5, NULL}},
        {"card button\nline a\nask 1\n", {CARDFORM_UNKNOWN_KIND, 3, 6, NULL}},
        {"card a2ui\n{}\n", {CARDFORM_UNKNOWN_KIND, 3, 6, NULL}},
        {"card mockup\npaper 1\nvariant 1\npage {\"id\":\"root\"}\n", {CARDFORM_BAD_NUMBER, 6, 6, NULL}},
        {"card mockup\npaper 1\nvariant 1\npage 1\ncomponent Button\n", {CARDFORM_UNKNOWN_WORD, 7, 1, NULL}},
        {"card question\nask 1\npress 1\n", {CARDFORM_UNKNOWN_WORD, 5, 1, NULL}},
    };
    for (size_t place = 0; place < sizeof attempts / sizeof attempts[0]; place++) refuses_cards(test, attempts[place].cards, attempts[place].wanted);
}

static void t_writing_refuses_what_would_read_otherwise(ctest_t *test) {
    example_card(test, 2)->lines[0].text = core_str_from_cstr("a\nrow 5 x");
    writes_nothing(test);
    example_card(test, 0)->lines[0].quote = 5;
    writes_nothing(test);
    example_card(test, 0)->lines[0].text = core_str_from_cstr("quote 5");
    writes_nothing(test);
    example_card(test, 0)->lines[2].number = 0;
    writes_nothing(test);
    cardform_line *row = &example_card(test, 2)->lines[1];
    row->number = 0;
    row->text = core_str_from_cstr("5 x");
    writes_nothing(test);
    example_card(test, 0)->lines[2].text = core_str_from_cstr("a");
    writes_nothing(test);
    example_card(test, 0)->lines[0].number = 7;
    writes_nothing(test);
    example_card(test, 0)->lines[2].quote = 7;
    writes_nothing(test);
    reads_cards(test, "card question\nask 1\n");
    answer.words = core_str_from_cstr("Hi\ncard mockup\npaper 1\nvariant 1\npage 1");
    writes_nothing(test);
}

static void t_writing_refuses_what_is_out_of_range(ctest_t *test) {
    (void)example_card(test, 0);
    answer.count = 7;
    writes_nothing(test);
    example_card(test, 0)->kind = CARDFORM_NO_KIND;
    writes_nothing(test);
    example_card(test, 0)->kind = CARDFORM_KINDS;
    writes_nothing(test);
    example_card(test, 0)->count = 44;
    writes_nothing(test);
    example_card(test, 5)->count = 44;
    writes_nothing(test);
    example_card(test, 0)->lines[0].field = CARDFORM_FIELDS;
    writes_nothing(test);
    example_card(test, 0)->lines[0].text = (core_str_t){NULL, 3};
    writes_nothing(test);
    (void)example_card(test, 0);
    answer.words = (core_str_t){NULL, 3};
    writes_nothing(test);
    (void)example_card(test, 0);
    CHECK(test, !cardform_write(NULL, &written.buf) && !cardform_write(&answer, NULL));
}

static void t_a_full_buffer_stays_as_it_was(ctest_t *test) {
    (void)example_card(test, 0);
    (void)core_buf_init(&written.buf, written.room, 100);
    core_buf_put_str(&written.buf, core_str_from_cstr("ab"));
    CHECK(test, !cardform_write(&answer, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "ab");
    CHECK(test, !core_buf_overflow(&written.buf));
    core_buf_put_str(&written.buf, cardform_kit_example());
    CHECK(test, core_buf_overflow(&written.buf) && !cardform_write(&answer, &written.buf));
    CHECK_EQ_STR(test, core_buf_cstr(&written.buf), "ab");
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    core_buf_put_str(&written.buf, core_str_from_cstr("ab"));
    CHECK(test, cardform_write(&answer, &written.buf) && core_buf_len(&written.buf) == 626);
}

static void t_a_buffer_that_ends_before_the_last_row_stays_as_it_was(ctest_t *test) {
    reads_cards(test, "card list\ntitle a\nrow 1 a\nrow 2 b\n");
    size_t shorter = core_buf_len(&made.buf) - (sizeof "row 2 b\n" - 1u);
    (void)core_buf_init(&written.buf, written.room, shorter + 1u);
    CHECK(test, !cardform_write(&answer, &written.buf));
    CHECK(test, core_buf_len(&written.buf) == 0 && !core_buf_overflow(&written.buf));
}

static void t_writing_refuses_more_than_16_kib(ctest_t *test) {
    reads(test, cardform_kit_full(&made, 136));
    writes(test, core_buf_str(&made.buf));
    CHECK_EQ_U64(test, core_buf_len(&written.buf), 16384);
    cardform_card *card = &answer.cards[1];
    card->lines[card->count - 1u].text = (core_str_t){answer.cards[0].lines[3].text.ptr, 137};
    (void)core_buf_init(&written.buf, written.room, sizeof written.room);
    CHECK(test, !cardform_write(&answer, &written.buf));
    CHECK_EQ_U64(test, core_buf_len(&written.buf), 0);
}

CTEST_SUITE("cardform_kind",
            {"each_kind_survives_writing_and_reading", t_each_kind_survives_writing_and_reading},
            {"each_card_survives_alone", t_each_card_survives_alone},
            {"the_fields_are_where_they_belong", t_the_fields_are_where_they_belong},
            {"the_fields_of_the_last_cards_are_where_they_belong", t_the_fields_of_the_last_cards_are_where_they_belong},
            {"the_order_of_the_fields_is_kept", t_the_order_of_the_fields_is_kept},
            {"spaces_around_a_changed_line_are_kept", t_spaces_around_a_changed_line_are_kept},
            {"r17_a_quote_has_a_number_and_no_words", t_r17_a_quote_has_a_number_and_no_words},
            {"r17_a_quote_and_usual_words_are_read", t_r17_a_quote_and_usual_words_are_read},
            {"r16_no_card_can_act", t_r16_no_card_can_act},
            {"writing_refuses_what_would_read_otherwise", t_writing_refuses_what_would_read_otherwise},
            {"writing_refuses_what_is_out_of_range", t_writing_refuses_what_is_out_of_range},
            {"a_full_buffer_stays_as_it_was", t_a_full_buffer_stays_as_it_was},
            {"a_buffer_that_ends_before_the_last_row_stays_as_it_was", t_a_buffer_that_ends_before_the_last_row_stays_as_it_was},
            {"writing_refuses_more_than_16_kib", t_writing_refuses_more_than_16_kib})
