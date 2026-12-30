#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/resilience/catalog/resilience_readme.h"
#include "lib/mod/resilience/catalog/resilience_warnings.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

enum { LINE_ROOM = 160, FIRST_LINES = 8, CELLS_BEHIND = 3, FILES_BETWEEN_TWO = 2 };

static char room[LINE_ROOM];
static core_buf_t made;

static core_str_t readme(void) {
    return (core_str_t){(const char *)resilience_readme, resilience_readme_len};
}

static void put(const char *text) {
    core_buf_put_str(&made, core_str_from_cstr(text));
}

static void begin(ctest_t *test) {
    CHECK(test, core_buf_init(&made, room, sizeof room));
    put("\n| ");
}

static core_str_t expect_once(ctest_t *test) {
    core_str_t head;
    core_str_t behind;
    bool found = core_str_split_once(readme(), core_buf_str(&made), &head, &behind);
    CHECK(test, !core_buf_overflow(&made));
    CHECK_EQ_STR(test, found ? core_buf_cstr(&made) : "not in the readme", core_buf_cstr(&made));
    CHECK(test, core_str_find(behind, core_buf_str(&made)) == CORE_NPOS);
    return behind;
}

static void expect_told_once(ctest_t *test) {
    core_str_t behind = expect_once(test);
    core_str_t line = resilience_kit_next(&behind, "\n");
    for (uint32_t cell = 0; cell < CELLS_BEHIND; cell++) {
        core_str_t text = core_str_trim(resilience_kit_next(&line, "|"));
        CHECK_EQ_STR(test, text.len > 0 ? core_buf_cstr(&made) : "an empty cell", core_buf_cstr(&made));
    }
}

static void t_the_first_lines_say_what_an_unknown_act_means(ctest_t *test) {
    core_str_t rest = readme();
    uint32_t found = 0;
    for (uint32_t line = 0; line < FIRST_LINES; line++) {
        core_str_t text = resilience_kit_next(&rest, "\n");
        found += core_str_find(text, core_str_from_cstr("may be done, or may still happen")) != CORE_NPOS;
    }
    CHECK_EQ_U64(test, found, 1);
}

static void t_each_entry_has_a_size_a_sender_a_reader_and_a_limit(ctest_t *test) {
    for (uint32_t place = 0; place < RESILIENCE_KIT_ENTRIES; place++) {
        begin(test);
        core_buf_put_u64(&made, place);
        put(" | `");
        put(resilience_library.entries[place]->name);
        put("` | ");
        core_buf_put_u64(&made, resilience_library.entries[place]->fixed_bytes);
        put(" | ");
        expect_told_once(test);
    }
}

static void put_row(core_str_t *line) {
    core_buf_put_str(&made, resilience_kit_next(line, "\t"));
    put(" `");
    core_buf_put_str(&made, resilience_kit_next(line, "\t"));
    put("` | ");
    core_buf_put_str(&made, resilience_kit_next(line, "\t"));
    put(" | ");
}

static void t_the_readme_has_each_row_of_the_warnings(ctest_t *test) {
    core_str_t rest = {(const char *)resilience_warnings, resilience_warnings_len};
    while (rest.len > 0) {
        core_str_t line = resilience_kit_next(&rest, "\n");
        begin(test);
        put_row(&line);
        core_buf_put_str(&made, resilience_kit_next(&line, "\t"));
        put(" | ");
        expect_told_once(test);
    }
}

static void t_a_warning_about_two_machines_begins_only_with_both(ctest_t *test) {
    core_str_t rest = {(const char *)resilience_warnings, resilience_warnings_len};
    uint32_t found = 0;
    while (rest.len > 0) {
        core_str_t line = resilience_kit_next(&rest, "\n");
        if (core_str_find(line, core_str_from_cstr("\tset machine about\t")) == CORE_NPOS) continue;
        begin(test);
        put_row(&line);
        core_str_t behind = expect_once(test);
        (void)resilience_kit_next(&behind, "|");
        core_str_t begins = resilience_kit_next(&behind, "|");
        CHECK_EQ_STR(test, core_str_find(begins, core_str_from_cstr("with `into` above 0")) != CORE_NPOS ? core_buf_cstr(&made) : "begins without a machine",
                     core_buf_cstr(&made));
        found++;
    }
    CHECK_EQ_U64(test, found, FILES_BETWEEN_TWO);
}

CTEST_SUITE("resilience_readme",
            {"the_first_lines_say_what_an_unknown_act_means", t_the_first_lines_say_what_an_unknown_act_means},
            {"each_entry_has_a_size_a_sender_a_reader_and_a_limit", t_each_entry_has_a_size_a_sender_a_reader_and_a_limit},
            {"the_readme_has_each_row_of_the_warnings", t_the_readme_has_each_row_of_the_warnings},
            {"a_warning_about_two_machines_begins_only_with_both", t_a_warning_about_two_machines_begins_only_with_both})
