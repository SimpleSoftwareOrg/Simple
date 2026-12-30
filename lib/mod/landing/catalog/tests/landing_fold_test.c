#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/tests/landing_fold.h"
#include "lib/mod/landing/catalog/tests/landing_kit.h"

enum { LINE_ROOM = 256, SAID_LEAST = 100 };

static landing_fold fold;

static uint32_t compare_line(ctest_t *test, core_str_t line) {
    core_str_t token;
    core_str_t rest = {line.ptr + 2, line.len - 2};
    uint32_t count = 0;
    while (rest.len > 0) {
        static char want_room[LINE_ROOM];
        static char have_room[LINE_ROOM];
        core_buf_t want;
        core_buf_t have;
        core_str_t what;
        (void)core_str_split_once(rest, core_str_from_cstr(" "), &token, &rest);
        (void)core_str_split_once(token, core_str_from_cstr("="), &what, NULL);
        CHECK(test, core_buf_init(&want, want_room, sizeof want_room) && core_buf_init(&have, have_room, sizeof have_room));
        CHECK(test, landing_fold_tell(&fold, what, &have));
        core_buf_put_str(&want, (core_str_t){token.ptr + what.len + 1, token.len - what.len - 1});
        CHECK_EQ_STR(test, core_buf_cstr(&have), core_buf_cstr(&want));
        count++;
    }
    return count;
}

static void t_a_fold_of_the_records_holds_what_the_stories_say(ctest_t *test) {
    const landing_kit_log *log = landing_kit_stories();
    uint32_t said = 0;
    landing_fold_begin(&fold);
    for (uint32_t index = 0; index < log->count; index++) {
        const landing_kit_line *line = &log->lines[index];
        if (line->kind == LANDING_KIT_EMPTY) landing_fold_begin(&fold);
        if (line->kind == LANDING_KIT_RECORD) landing_fold_record(&fold, line->number, landing_library.entries[line->entry], line->payload);
        if (line->kind == LANDING_KIT_HOLDS) said += compare_line(test, line->text);
        CHECK_EQ_U64(test, fold.refused, 0);
    }
    CHECK(test, said > SAID_LEAST);
}

CTEST_SUITE("landing_fold", {"a_fold_of_the_records_holds_what_the_stories_say", t_a_fold_of_the_records_holds_what_the_stories_say})
