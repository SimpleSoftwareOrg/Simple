#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/screenline/screenline.h"

typedef struct screenline_pinned_reason {
    screenreason reason;
    uint16_t number;
} screenline_pinned_reason;

typedef struct screenline_pinned_word {
    const char *line;
    screenline_word word;
    uint8_t number;
} screenline_pinned_word;

static const screenline_pinned_reason pinned_reasons[] = {
    {SCREENREASON_NONE, 0},
    {SCREENREASON_FORM, 1},
    {SCREENREASON_WORD, 2},
    {SCREENREASON_LATER, 3},
    {SCREENREASON_COUNT, 4},
    {SCREENREASON_ALONE, 5},
    {SCREENREASON_SEEN, 6},
    {SCREENREASON_NO_PAGE, 7},
    {SCREENREASON_NOT_SHOWN, 8},
    {SCREENREASON_NO_BLOCK, 9},
    {SCREENREASON_ALREADY, 10},
    {SCREENREASON_TARGET, 11},
    {SCREENREASON_KEY, 12},
    {SCREENREASON_VALUE, 13},
    {SCREENREASON_FULL, 14},
    {SCREENREASON_EMPTY, 15},
    {SCREENREASON_READS, 16},
    {SCREENREASON_SHEET, 17},
    {SCREENREASON_TITLE, 18},
    {SCREENREASON_OWN_PAGES, 19},
    {SCREENREASON_ROOM, 20},
    {SCREENREASON_NO_UNDO, 21},
    {SCREENREASON_OWNER, 22},
    {SCREENREASON_PERSON, 23},
    {SCREENREASON_GROUP, 24},
    {SCREENREASON_SAME, 25},
    {SCREENREASON_CLUB_TITLE, 26},
    {SCREENREASON_TAKEN, 27},
    {SCREENREASON_NEW_NAME, 28},
    {SCREENREASON_PLACE, 29},
    {SCREENREASON_SOURCE, 30},
    {SCREENREASON_WITH, 31},
    {SCREENREASON_COLUMN, 32},
    {SCREENREASON_ADOPT, 33},
    {SCREENREASON_FILTER, 34},
    {SCREENREASON_OWN_LISTS, 35},
    {SCREENREASON_BY_HAND, 36},
    {SCREENREASON_FORM_LIST, 37},
    {SCREENREASON_WEIGHT, 38},
    {SCREENREASON_DAY, 39},
    {SCREENREASON_PAIRS, 40},
    {SCREENREASON_CLUB_PAGES, 41},
    {SCREENREASON_NEWER, 42},
    {SCREENREASON_COMPILED, 43},
    {SCREENREASON_CLOSED, 44},
    {SCREENREASON_ADDED, 45},
    {SCREENREASON_SETS, 46},
    {SCREENREASON_SIZES, 47},
};

static const screenline_pinned_word pinned_words[] = {
    {"move a top .", SCREENLINE_MOVE, 1},
    {"add a", SCREENLINE_ADD, 2},
    {"close a", SCREENLINE_CLOSE, 3},
    {"set a b c", SCREENLINE_SET, 4},
    {"size a full", SCREENLINE_SIZE, 5},
    {"title a", SCREENLINE_TITLE, 6},
    {"new my_a a", SCREENLINE_NEW, 7},
    {"drop", SCREENLINE_DROP, 8},
    {"undo", SCREENLINE_UNDO, 9},
    {"standard", SCREENLINE_STANDARD, 10},
    {"adopt 1", SCREENLINE_ADOPT, 11},
    {"from a.b", SCREENLINE_FROM, 12},
    {"with a b", SCREENLINE_WITH, 13},
    {"columns a", SCREENLINE_COLUMNS, 14},
    {"rows 1", SCREENLINE_ROWS, 15},
    {"sort a up", SCREENLINE_SORT, 16},
    {"only a b", SCREENLINE_ONLY, 17},
};

static void t_all_47_reasons_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof pinned_reasons / sizeof pinned_reasons[0], 48);
    for (size_t index = 0; index < 48; index++) CHECK_EQ_U64(test, pinned_reasons[index].reason, pinned_reasons[index].number);
    CHECK_EQ_U64(test, SCREENREASON_NONE, 0);
}

static void t_all_17_words_keep_their_numbers_and_names(ctest_t *test) {
    static const screenline_limits limits = {96, 16, 1552, 0};
    screenline line;
    CHECK_EQ_U64(test, sizeof pinned_words / sizeof pinned_words[0], 17);
    for (size_t index = 0; index < 17; index++) {
        CHECK_EQ_U64(test, pinned_words[index].word, pinned_words[index].number);
        CHECK_EQ_U64(test, screenline_read(&limits, core_str_from_cstr(pinned_words[index].line), &line), 0);
        CHECK_EQ_U64(test, line.word, pinned_words[index].number);
    }
}

CTEST_SUITE("screenline_pinned",
    { "all_47_reasons_keep_their_numbers", t_all_47_reasons_keep_their_numbers },
    { "all_17_words_keep_their_numbers_and_names", t_all_17_words_keep_their_numbers_and_names })
