#include "lib/fmt/cardform/src/cardform_internal.h"

enum {
    LINE = 1u << CARDFORM_LINE,
    ASK = 1u << CARDFORM_ASK,
    NAME = 1u << CARDFORM_NAME,
    VALUE = 1u << CARDFORM_VALUE,
    UNIT = 1u << CARDFORM_UNIT,
    TIME = 1u << CARDFORM_TIME,
    SOURCE = 1u << CARDFORM_SOURCE,
    POINT = 1u << CARDFORM_POINT,
    TITLE = 1u << CARDFORM_TITLE,
    ROW = 1u << CARDFORM_ROW,
    BEFORE = 1u << CARDFORM_BEFORE,
    AFTER = 1u << CARDFORM_AFTER,
    PAPER = 1u << CARDFORM_PAPER,
    CHANGE = 1u << CARDFORM_CHANGE,
    SAME = 1u << CARDFORM_SAME,
    MINUS = 1u << CARDFORM_MINUS,
    PLUS = 1u << CARDFORM_PLUS,
    VARIANT = 1u << CARDFORM_VARIANT,
    PAGE = 1u << CARDFORM_PAGE,
    ANSWER = 1u << CARDFORM_ANSWER
};

const cardform_row cardform_rows[CARDFORM_FIELDS] = {
    [CARDFORM_LINE] = {"line", "line WORDS or line quote NUMBER", CARDFORM_LINE, CARDFORM_TYPE_TEXT},
    [CARDFORM_ASK] = {"ask", "ask NUMBER", CARDFORM_ASK, CARDFORM_TYPE_NUMBER},
    [CARDFORM_NAME] = {"name", "name WORDS or name quote NUMBER", CARDFORM_NAME, CARDFORM_TYPE_TEXT},
    [CARDFORM_VALUE] = {"value", "value DECIMAL", CARDFORM_VALUE, CARDFORM_TYPE_DECIMAL},
    [CARDFORM_UNIT] = {"unit", "unit WORDS", CARDFORM_UNIT, CARDFORM_TYPE_PLAIN},
    [CARDFORM_TIME] = {"time", "time YYYY-MM-DDTHH:MMZ", CARDFORM_TIME, CARDFORM_TYPE_TIME},
    [CARDFORM_SOURCE] = {"source", "source NUMBER", CARDFORM_SOURCE, CARDFORM_TYPE_NUMBER},
    [CARDFORM_POINT] = {"point", "point DECIMAL", CARDFORM_POINT, CARDFORM_TYPE_DECIMAL},
    [CARDFORM_TITLE] = {"title", "title WORDS or title quote NUMBER", CARDFORM_TITLE, CARDFORM_TYPE_TEXT},
    [CARDFORM_ROW] = {"row", "row NUMBER WORDS or row NUMBER quote NUMBER", CARDFORM_ROW, CARDFORM_TYPE_ROW},
    [CARDFORM_BEFORE] = {"before", "before WORDS or before quote NUMBER", CARDFORM_BEFORE, CARDFORM_TYPE_TEXT},
    [CARDFORM_AFTER] = {"after", "after WORDS or after quote NUMBER", CARDFORM_AFTER, CARDFORM_TYPE_TEXT},
    [CARDFORM_PAPER] = {"paper", "paper NUMBER", CARDFORM_PAPER, CARDFORM_TYPE_NUMBER},
    [CARDFORM_CHANGE] = {"change", "change NUMBER", CARDFORM_CHANGE, CARDFORM_TYPE_NUMBER},
    [CARDFORM_SAME] = {"same", "same TEXT, same quote NUMBER or same alone", CARDFORM_SAME, CARDFORM_TYPE_RAW},
    [CARDFORM_MINUS] = {"minus", "minus TEXT, minus quote NUMBER or minus alone", CARDFORM_MINUS, CARDFORM_TYPE_RAW},
    [CARDFORM_PLUS] = {"plus", "plus TEXT, plus quote NUMBER or plus alone", CARDFORM_PLUS, CARDFORM_TYPE_RAW},
    [CARDFORM_VARIANT] = {"variant", "variant NUMBER, at most 9999", CARDFORM_VARIANT, CARDFORM_TYPE_SMALL},
    [CARDFORM_PAGE] = {"page", "page NUMBER, at most 9999", CARDFORM_PAGE, CARDFORM_TYPE_SMALL},
    [CARDFORM_ANSWER] = {"answer", "answer WORDS", CARDFORM_ANSWER, CARDFORM_TYPE_PLAIN},
};

const cardform_shape cardform_shapes[CARDFORM_KINDS] = {
    [CARDFORM_NO_KIND] = {"", "", CARDFORM_NO_KIND, {{0}}},
    [CARDFORM_REQUEST] = {"request", "line, ask", CARDFORM_REQUEST, {{"1 to 5 times line", LINE, 1, 5}, {"one ask", ASK, 1, 1}}},
    [CARDFORM_FIGURE] = {"figure",
                         "name, value, unit, time, source, point",
                         CARDFORM_FIGURE,
                         {{"one name", NAME, 1, 1},
                          {"one value", VALUE, 1, 1},
                          {"one unit", UNIT, 1, 1},
                          {"one time", TIME, 1, 1},
                          {"one source", SOURCE, 1, 1},
                          {"at most 24 times point", POINT, 0, 24}}},
    [CARDFORM_LIST] = {"list", "title, row", CARDFORM_LIST, {{"one title", TITLE, 1, 1}, {"1 to 10 times row", ROW, 1, 10}}},
    [CARDFORM_DIFFERENCE] = {"difference",
                             "before, after, paper, change, same, minus, plus",
                             CARDFORM_DIFFERENCE,
                             {{"one before", BEFORE, 1, 1},
                              {"one after", AFTER, 1, 1},
                              {"one paper or change", PAPER | CHANGE, 1, 1},
                              {"1 to 40 times same, minus or plus", SAME | MINUS | PLUS, 1, 40}}},
    [CARDFORM_MOCKUP] = {"mockup",
                         "paper, variant, page",
                         CARDFORM_MOCKUP,
                         {{"one paper", PAPER, 1, 1}, {"one variant", VARIANT, 1, 1}, {"one page", PAGE, 1, 1}}},
    [CARDFORM_QUESTION] = {"question", "ask, answer", CARDFORM_QUESTION, {{"one ask, or 2 to 4 times answer", ASK | ANSWER, 1, 4}}},
};

const cardform_need *cardform_need_of(cardform_kind kind, cardform_field field) {
    const cardform_need *needs = cardform_shapes[kind].needs;
    for (uint32_t place = 0; place < CARDFORM_NEEDS; place++) {
        if ((needs[place].fields >> field & 1u) != 0u) return &needs[place];
    }
    return NULL;
}

bool cardform_same(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

const cardform_line *cardform_next(const cardform_card *card, cardform_field field, const cardform_line *after) {
    const cardform_line *line = after == NULL ? card->lines : after + 1;
    while (line < card->lines + card->count && line->field != field) line++;
    return line < card->lines + card->count ? line : NULL;
}
