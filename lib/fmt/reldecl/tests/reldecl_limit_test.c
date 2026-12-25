#include "ctest/ctest.h"
#include "lib/fmt/reldecl/tests/reldecl_kit.h"

static reldecl decl;
static reldecl_refusal why;
static reldecl_kit_text given;

static bool reads(const char *rows) {
    return reldecl_read(reldecl_kit_rows(&given, rows), &decl, &why);
}

static bool reads_text(const char *text) {
    return reldecl_read(core_str_from_cstr(text), &decl, &why);
}

static bool refused(reldecl_reason reason, uint32_t line, const char *word) {
    return decl.count == 0 && reldecl_kit_is(&why, reason, line, word);
}

static bool reads_long(const char *before, uint32_t count, const char *behind) {
    reldecl_kit_start(&given);
    reldecl_kit_put(&given, "reldecl 1\n");
    reldecl_kit_put(&given, before);
    reldecl_kit_repeat(&given, 'a', count);
    reldecl_kit_put(&given, behind);
    reldecl_kit_put(&given, "\nend\n");
    return reldecl_read(core_buf_str(&given.buf), &decl, &why);
}

static bool reads_numbered(const char *before, const char *behind, uint32_t count) {
    reldecl_kit_start(&given);
    reldecl_kit_put(&given, "reldecl 1\n");
    reldecl_kit_numbered(&given, before, behind, count);
    reldecl_kit_put(&given, "end\n");
    return reldecl_read(core_buf_str(&given.buf), &decl, &why);
}

static void t_names_and_texts_have_a_length(ctest_t *test) {
    static const struct {
        const char *before;
        const char *behind;
        uint32_t most;
        reldecl_reason reason;
    } rows[] = {
        {"place ", "", 47, RELDECL_BAD_NAME},
        {"change ", " b any", 47, RELDECL_BAD_NAME},
        {"change a ", " any", 47, RELDECL_BAD_NAME},
        {"figure ", " count worse up alarm 1", 32, RELDECL_BAD_NAME},
        {"person no ", "", 120, RELDECL_BAD_TEXT},
        {"says ", "", 80, RELDECL_BAD_TEXT},
    };
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        CHECK(test, reads_long(rows[place].before, rows[place].most, rows[place].behind));
        CHECK(test, !reads_long(rows[place].before, rows[place].most + 1u, rows[place].behind));
        CHECK(test, why.reason == rows[place].reason && why.line == 2 && why.word.len == rows[place].most + 1u);
    }
}

static void t_three_conditions_and_not_four(ctest_t *test) {
    CHECK(test, reads("change a b where c=1 where d=-2 where e=3 from +1 to +2"));
    CHECK(test, decl.rows[0].where_count == 3 && decl.rows[0].wheres[1].value == -2 && decl.rows[0].wheres[2].value == 3);
    CHECK(test, !reads("change a b where c=1 where d=2 where e=3 where country=4 from +1 to +2"));
    CHECK(test, refused(RELDECL_TOO_MANY, 2, "country=4"));
}

static void t_a_fifth_place_is_refused(ctest_t *test) {
    CHECK(test, reads_numbered("place a", "\n", 4) && decl.count == 4);
    CHECK(test, !reads_numbered("place a", "\n", 5) && refused(RELDECL_TOO_MANY, 6, "place"));
}

static void t_a_ninth_figure_is_refused(ctest_t *test) {
    CHECK(test, reads_numbered("figure a", " count worse up alarm 1\n", 8) && decl.count == 8);
    CHECK(test, !reads_numbered("figure a", " count worse up alarm 1\n", 9) && refused(RELDECL_TOO_MANY, 10, "figure"));
}

static void t_one_time_one_person_one_sentence(ctest_t *test) {
    CHECK(test, !reads("time 4x\ntime 5x") && refused(RELDECL_TOO_MANY, 3, "time"));
    CHECK(test, !reads("person no a\nperson no b") && refused(RELDECL_TOO_MANY, 3, "person"));
    CHECK(test, !reads("says a\nsays b") && refused(RELDECL_TOO_MANY, 3, "says"));
}

static void t_sixty_four_rows_and_not_more(ctest_t *test) {
    CHECK(test, reads_numbered("new a", "\n", 64) && decl.count == 64 && decl.rows[63].line == 65);
    CHECK(test, !reads_numbered("new a", "\n", 65) && refused(RELDECL_TOO_MANY, 66, "new"));
    reldecl_kit_start(&given);
    reldecl_kit_put(&given, "reldecl 1\n");
    reldecl_kit_numbered(&given, "new a", "\n", 60);
    reldecl_kit_numbered(&given, "unread a", "\n", 5);
    reldecl_kit_put(&given, "end\n");
    CHECK(test, !reldecl_read(core_buf_str(&given.buf), &decl, &why) && refused(RELDECL_TOO_MANY, 66, "unread"));
}

static void t_a_name_twice_is_refused(ctest_t *test) {
    static const char *const twice[] = {"new a\nnew a", "unread a\nunread a", "place a\nplace a",
                                        "figure a ms worse up alarm 1\nfigure a count worse up alarm 2"};
    for (size_t place = 0; place < sizeof twice / sizeof twice[0]; place++) {
        CHECK(test, !reads(twice[place]) && refused(RELDECL_TWICE, 3, "a"));
    }
    CHECK(test, reads("new a\nunread a"));
    CHECK(test, reads("change a b any\nchange a b any") && decl.count == 2);
}

static void t_a_text_that_was_cut_is_refused(ctest_t *test) {
    core_str_t text = core_str_from_cstr(RELDECL_EXAMPLE);
    text.len--;
    CHECK(test, !reldecl_read(text, &decl, &why) && refused(RELDECL_CUT, 10, ""));
    text.len -= 3u;
    CHECK(test, !reldecl_read(text, &decl, &why) && refused(RELDECL_CUT, 10, ""));
    CHECK(test, !reads_text("reldecl 1\n") && refused(RELDECL_CUT, 2, ""));
    CHECK(test, !reads_text("") && refused(RELDECL_BAD_SIZE, 0, ""));
}

static void t_nothing_stands_behind_the_end(ctest_t *test) {
    CHECK(test, !reads_text(RELDECL_EXAMPLE "\n") && refused(RELDECL_AFTER_END, 10, ""));
    CHECK(test, !reads_text(RELDECL_EXAMPLE "new a\n") && refused(RELDECL_AFTER_END, 10, ""));
}

static void t_another_version_is_refused(ctest_t *test) {
    CHECK(test, !reads_text("reldecl 2\nend\n") && refused(RELDECL_BAD_VERSION, 1, "reldecl 2"));
    CHECK(test, !reads_text("reldecl 11\nend\n") && refused(RELDECL_BAD_VERSION, 1, "reldecl 11"));
    CHECK(test, !reads_text("end\n") && refused(RELDECL_BAD_VERSION, 1, "end"));
}

static void t_spaces_and_bytes_nobody_sees_are_refused(ctest_t *test) {
    static const char *const spaces[] = {" new a", "new  a", "new a ", ""};
    static const char *const bytes[] = {"new\ta", "says a\x7F", "says a\xE2\x80\xAE", "says a\xFF", "new a\r"};
    for (size_t place = 0; place < sizeof spaces / sizeof spaces[0]; place++) {
        CHECK(test, !reads(spaces[place]) && refused(RELDECL_BAD_SPACE, 2, ""));
    }
    for (size_t place = 0; place < sizeof bytes / sizeof bytes[0]; place++) {
        CHECK(test, !reads(bytes[place]) && refused(RELDECL_BAD_BYTE, 2, ""));
    }
    CHECK(test, reads("says caf\xC3\xA9 \xE2\x9D\xA4\xEF\xB8\x8F"));
}

static void t_a_call_without_its_parts_is_refused(ctest_t *test) {
    CHECK(test, reads("new a"));
    CHECK(test, !reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), &decl, NULL) && decl.count == 0);
    CHECK(test, !reldecl_read(core_str_from_cstr(RELDECL_EXAMPLE), NULL, &why) && why.reason == RELDECL_BAD_ARGUMENT);
    CHECK(test, !reldecl_read((core_str_t){NULL, 3}, &decl, &why) && refused(RELDECL_BAD_ARGUMENT, 0, ""));
}

CTEST_SUITE("reldecl_limit",
            {"names_and_texts_have_a_length", t_names_and_texts_have_a_length},
            {"three_conditions_and_not_four", t_three_conditions_and_not_four},
            {"a_fifth_place_is_refused", t_a_fifth_place_is_refused},
            {"a_ninth_figure_is_refused", t_a_ninth_figure_is_refused},
            {"one_time_one_person_one_sentence", t_one_time_one_person_one_sentence},
            {"sixty_four_rows_and_not_more", t_sixty_four_rows_and_not_more},
            {"a_name_twice_is_refused", t_a_name_twice_is_refused},
            {"a_text_that_was_cut_is_refused", t_a_text_that_was_cut_is_refused},
            {"nothing_stands_behind_the_end", t_nothing_stands_behind_the_end},
            {"another_version_is_refused", t_another_version_is_refused},
            {"spaces_and_bytes_nobody_sees_are_refused", t_spaces_and_bytes_nobody_sees_are_refused},
            {"a_call_without_its_parts_is_refused", t_a_call_without_its_parts_is_refused})
