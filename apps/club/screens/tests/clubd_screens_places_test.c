#include "apps/club/face/screens_texts.h"
#include "apps/club/screens/clubd_screens.h"
#include "apps/club/screens/clubd_screens_places.h"
#include "ctest/ctest.h"
#include "lib/base/core/parse.h"

enum { PLACES = sizeof clubd_screens_places / sizeof clubd_screens_places[0] };

typedef struct places_line {
    core_str_t kind;
    core_str_t number;
    core_str_t name;
    core_str_t text;
} places_line;

static bool places_next(core_str_t *rest, places_line *line) {
    const core_str_t space = core_str_from_cstr(" ");
    core_str_t tail = {0};
    core_str_t whole = {0};
    return core_str_split_once(*rest, core_str_from_cstr("\n"), &whole, rest) && core_str_split_once(whole, space, &line->kind, &tail) &&
           core_str_split_once(tail, space, &line->number, &tail) && core_str_split_once(tail, space, &line->name, &line->text);
}

static void t_every_place_is_the_line_that_the_texts_hold(ctest_t *test) {
    core_str_t rest = {(const char *)face_screens_texts, face_screens_texts_len};
    for (uint32_t place = 0; place < PLACES; place++) {
        places_line line = {0};
        core_str_t text = {0};
        uint64_t number = 0;
        CHECK(test, places_next(&rest, &line));
        const uint8_t kind = core_str_eq(line.kind, core_str_from_cstr("page")) ? SCREENBOOK_PAGE : SCREENBOOK_BLOCK;
        CHECK_EQ_U64(test, clubd_screens_places[place].kind, kind);
        CHECK(test, core_parse_u64(line.number, &number));
        CHECK_EQ_U64(test, clubd_screens_standard_number(kind, line.name), number);
        CHECK(test, clubd_screens_standard(kind, line.name, &text));
        CHECK(test, text.ptr == line.text.ptr);
        CHECK_EQ_U64(test, text.len, line.text.len);
    }
    CHECK_EQ_U64(test, rest.len, 0);
}

static void t_a_name_that_is_not_there_has_no_text(ctest_t *test) {
    core_str_t text = {0};
    CHECK(test, !clubd_screens_standard(SCREENBOOK_PAGE, core_str_from_cstr("nowhere"), &text));
    CHECK_EQ_U64(test, clubd_screens_standard_number(SCREENBOOK_BLOCK, core_str_from_cstr("nowhere")), 0);
}

CTEST_SUITE("clubd_screens_places", {"every_place_is_the_line_that_the_texts_hold", t_every_place_is_the_line_that_the_texts_hold},
            {"a_name_that_is_not_there_has_no_text", t_a_name_that_is_not_there_has_no_text}, )
