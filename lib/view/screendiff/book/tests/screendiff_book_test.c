#include "ctest/ctest.h"
#include "lib/view/screendiff/book/screendiff_book.h"

enum { DIFF_ARENA_BYTES = 262144, DIFF_OUT_BYTES = 4096 };

static screenbook_book diff_book;

static bool diff_standard(uint8_t kind, core_str_t name, core_str_t *text) {
    static const char month[] = "{\"title\":\"The month\",\"settings\":[{\"key\":\"days\",\"title\":\"Days ahead\"},{\"key\":\"bare\"}]}";
    if (kind == SCREENBOOK_BLOCK && core_str_eq(name, core_str_from_cstr("month"))) *text = core_str_from_cstr(month);
    else if (kind == SCREENBOOK_PAGE && core_str_eq(name, core_str_from_cstr("money"))) *text = core_str_from_cstr("{\"title\":\"Money\"}");
    else if (core_str_eq(name, core_str_from_cstr("broken"))) *text = core_str_from_cstr("{");
    else return false;
    return true;
}

static const char *diff_told(uint8_t kind, const char *before, const char *after) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char room[DIFF_ARENA_BYTES];
    static char told[DIFF_OUT_BYTES];
    static const screendoc_press presses[] = {{.name = "post.approve", .says = "Approves a post"},
                                              {.name = "post.stop", .says = "Stops it", .word = "Stop now"}};
    static const screendoc_rules rules = {.presses = presses, .press_count = 2};
    const screendiff_book_ask ask = {.book = &diff_book, .rules = &rules, .standard = diff_standard, .before = core_str_from_cstr(before),
                                     .after = core_str_from_cstr(after), .kind = kind};
    core_arena_t arena;
    core_buf_t out;
    CORE_ARENA_START(&arena, room);
    CORE_BUF_START(&out, told);
    const screendiff *found = screendiff_book_read(&ask, &arena);
    if (found == NULL) return "not read";
    screendiff_tell(found, &out);
    return core_buf_cstr(&out);
}

static void t_titles_come_from_what_stands(ctest_t *test) {
    CHECK_EQ_STR(test, diff_told(SCREENBOOK_PAGE, "{\"blocks\":[]}",
                                 "{\"blocks\":[{\"block\":\"month\"},{\"block\":\"a_b\"},{\"block\":\"broken\"}],\"parent\":\"money\"}"),
                 "\n- The way back leads to \"Money\", before there was none.\n- \"The month\" is new on the page, at the top. (month)\n"
                 "- \"a b\" is new on the page, as the second block. (a_b)\n- \"broken\" is new on the page, at the end. (broken)");
    CHECK_EQ_STR(test, diff_told(SCREENBOOK_PAGE, "{\"blocks\":[{\"block\":\"month\"}]}",
                                 "{\"blocks\":[{\"block\":\"month\",\"settings\":{\"days\":\"14\",\"bare\":\"2\",\"no_such\":\"3\"}}]}"),
                 "\n- \"The month\": Days ahead is 14, before its usual value. (month)\n- \"The month\": bare is 2, before its usual value. (month)\n"
                 "- \"The month\": no such is 3, before its usual value. (month)");
}

static void t_deeds_come_from_the_program(ctest_t *test) {
    CHECK_EQ_STR(test, diff_told(SCREENBOOK_BLOCK, "{\"document\":[{\"id\":\"go\",\"action\":{\"event\":{\"name\":\"post.approve\"}}}]}",
                                 "{\"document\":[{\"id\":\"go\",\"action\":{\"event\":{\"name\":\"post.stop\"}}}]}"),
                 "\n- The button \"go\" does \"Stop now\" now, before: does \"Approves a post\".");
}

static void t_what_is_no_document_gives_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, diff_told(SCREENBOOK_BLOCK, "{\"title\":\"a\"}", "{"), "not read");
}

CTEST_SUITE("screendiff_book", {"titles_come_from_what_stands", t_titles_come_from_what_stands},
            {"deeds_come_from_the_program", t_deeds_come_from_the_program},
            {"what_is_no_document_gives_nothing", t_what_is_no_document_gives_nothing})
