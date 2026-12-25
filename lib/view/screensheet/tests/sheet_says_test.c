#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

typedef struct says_row {
    const char *instruction;
    uint16_t reason;
    const char *sentence;
} says_row;

static const says_row says_rows[] = {
    {"move  a", 1, "This line cannot be read. One space between words, at most 96 bytes. Example: move coming top ."},
    {"paint a red", 2, "There is no instruction \"paint\" for a page. There are: move, add, close, set, size, title, undo, standard."},
    {"new my_bar Bar", 2, "There is no instruction \"new\" for a page. There are: move, add, close, set, size, title, undo, standard."},
    {"drop", 2, "There is no instruction \"drop\" for a page. There are: move, add, close, set, size, title, undo, standard."},
    {"adopt 7", 2, "There is no instruction \"adopt\" for a page. There are: move, add, close, set, size, title, undo, standard."},
    {"sort a up", 2, "There is no instruction \"sort\" for a page. There are: move, add, close, set, size, title, undo, standard."},
    {"left a", 3, "Side by side comes later. Use \"size NAME half\" for width."},
    {"close x", 8, "\"x\" is not on this page."},
    {"add nothing", 9, "There is no block \"nothing\" for you."},
    {"add a top .", 10, "\"a\" is on this page already. Use move to give it another place."},
    {"move a top x", 11, "The place \"x\" is not on this page."},
    {"set a colour red", 12, "\"a\" has no setting \"colour\". It has: rows, show, shelf, span."},
    {"set w colour red", 12, "\"w\" has no setting \"colour\". It has: none."},
    {"set a rows 50", 13, "rows of \"a\" can be 3 to 40."},
    {"set a span 20", 13, "span of \"a\" can be 10 to 50 in steps of 20."},
    {"set a show never", 13, "show of \"a\" can be always, line, standard."},
    {"title a\xe2\x80\xae", 18, "A title has 1 to 40 letters and no hidden signs."},
    {"undo", 21, "There is nothing more to take back."},
    {"standard", 25, "It is so already. Nothing was changed."},
    {"title Bar", 26, "Only an owner can change the title of a page of the club."},
    {"add z", 29, "\"z\" cannot stand on this page."},
};

static void t_every_refusal_says_its_sentence(ctest_t *test) {
    for (size_t index = 0; index < sizeof says_rows / sizeof says_rows[0]; index++) {
        sheet_kit_try how = {.compiled = "a w", .present = "", .instruction = says_rows[index].instruction};
        CHECK_EQ_U64(test, sheet_kit_apply(&how), says_rows[index].reason);
        CHECK_EQ_STR(test, sheet_kit_sentence(), says_rows[index].sentence);
        CHECK_EQ_STR(test, sheet_kit_text(), "");
    }
}

static const char *says_of(uint16_t reason, size_t room, bool *said) {
    static char out[256];
    core_buf_t text;
    screensheet_fault fault = {.reason = reason, .most = 12};
    (void)core_buf_init(&text, out, room);
    *said = screensheet_says(&fault, &text);
    return core_buf_cstr(&text);
}

static void t_sentences_of_the_page_itself(ctest_t *test) {
    bool said = false;
    CHECK_EQ_STR(test, says_of(4, 256, &said), "No line can be taken just now.");
    CHECK_EQ_STR(test, says_of(15, 256, &said), "A page needs at least one block.");
    CHECK_EQ_STR(test, says_of(42, 256, &said), "This page holds settings of a newer version. Only \"undo\" and \"standard\" work just now.");
    CHECK(test, said);
}

static void t_a_reason_of_somebody_else_or_a_small_room_says_nothing(ctest_t *test) {
    bool said = true;
    CHECK_EQ_STR(test, says_of(0, 256, &said), "");
    CHECK(test, !said);
    CHECK_EQ_STR(test, says_of(6, 256, &said), "");
    CHECK(test, !said);
    CHECK_EQ_STR(test, says_of(15, 32, &said), "");
    CHECK(test, !said);
    CHECK_EQ_U64(test, strlen(says_of(15, 33, &said)), 32);
    CHECK(test, said);
}

CTEST_SUITE("screensheet_says",
    { "every_refusal_says_its_sentence", t_every_refusal_says_its_sentence },
    { "sentences_of_the_page_itself", t_sentences_of_the_page_itself },
    { "a_reason_of_somebody_else_or_a_small_room_says_nothing", t_a_reason_of_somebody_else_or_a_small_room_says_nothing })
