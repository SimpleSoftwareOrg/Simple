#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/short_title/short_title.h"

enum { LONG_BYTES = 400 };

static const char ELLIPSIS[] = "\u2026";

static void t_what_fits_stays(ctest_t *test) {
    char room[SHORT_TITLE_BYTES];
    CHECK(test, core_str_eq(short_title(core_str_from_cstr("Quiz night"), room), core_str_from_cstr("Quiz night")));
    CHECK_EQ_U64(test, short_title(core_str_from_cstr(""), room).len, 0u);
}

static void t_a_cut_stands_after_a_word(ctest_t *test) {
    char room[SHORT_TITLE_BYTES];
    const core_str_t got = short_title(core_str_from_cstr("Slow music and long letters: an evening for everybody who still writes"), room);
    CHECK(test, core_str_eq(got, core_str_from_cstr("Slow music and long letters: an evening for everybody who\u2026")));
}

static bool title_is_whole(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        size_t step = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

static void t_every_length_of_every_sign_fits(ctest_t *test) {
    static const char *const signs[] = {"a", "\u044f", "\u20ac", "\U0001F600", " ", "a ", "\u044f "};
    static char room[SHORT_TITLE_BYTES];
    static char text[LONG_BYTES];
    for (size_t index = 0; index < sizeof signs / sizeof *signs; index++) {
        size_t len = 0;
        while (len + strlen(signs[index]) <= sizeof text) {
            core_str_t got;
            memcpy(text + len, signs[index], strlen(signs[index]));
            len += strlen(signs[index]);
            got = short_title((core_str_t){text, len}, room);
            if (got.ptr == text) continue;
            CHECK(test, got.len <= sizeof room && got.len > strlen(ELLIPSIS));
            CHECK(test, title_is_whole(got));
            CHECK_EQ_MEM(test, got.ptr + got.len - strlen(ELLIPSIS), strlen(ELLIPSIS), ELLIPSIS, strlen(ELLIPSIS));
        }
    }
}

CTEST_SUITE("short_title", {"what_fits_stays", t_what_fits_stays}, {"a_cut_stands_after_a_word", t_a_cut_stands_after_a_word},
            {"every_length_of_every_sign_fits", t_every_length_of_every_sign_fits})
