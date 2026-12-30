#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/designform/tests/designform_kit.h"

#define HASH "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define ID "0123456789abcdef0123456789abcdef01234567"

enum { DESIGN_LINES = 6, SHORT_LINES = 4 };

static designform form;
static designform_refusal why;
static kit_text made;

static void more(const char *text) {
    core_buf_put_str(&made.buf, core_str_from_cstr(text));
}

static void reads(ctest_t *test, uint32_t count) {
    CHECK(test, designform_read(core_buf_str(&made.buf), &form, &why));
    CHECK_EQ_U64(test, form.count, count);
}

static void refuses(ctest_t *test, designform_reason reason, uint32_t line, uint32_t column) {
    CHECK(test, !designform_read(core_buf_str(&made.buf), &form, &why));
    CHECK_EQ_U64(test, why.reason, reason);
    CHECK_EQ_U64(test, why.line, line);
    CHECK_EQ_U64(test, why.column, column);
}

static void most(ctest_t *test, designform_kind kind, const char *pattern, uint32_t limit) {
    uint32_t lines = kind == DESIGNFORM_DESIGN ? DESIGN_LINES : SHORT_LINES;
    designform_start(&made, kind);
    designform_repeat(&made, pattern, limit);
    reads(test, lines - 2u + limit);
    designform_start(&made, kind);
    designform_repeat(&made, pattern, limit + 1u);
    refuses(test, DESIGNFORM_TOO_MANY, lines + limit + 1u, 1);
}

static void t_as_many_lines_as_allowed_and_one_more(ctest_t *test) {
    most(test, DESIGNFORM_DESIGN, "in a from b#\n", 64);
    most(test, DESIGNFORM_DESIGN, "out a# to record\n", 64);
    most(test, DESIGNFORM_DESIGN, "on a# gives b\n", 64);
    most(test, DESIGNFORM_DESIGN, "event a# draft b:u8\n", 128);
    most(test, DESIGNFORM_DESIGN, "keeps a\n", 16);
    most(test, DESIGNFORM_DESIGN, "limit a\n", 16);
    most(test, DESIGNFORM_DESIGN, "child a#\n", 32);
    most(test, DESIGNFORM_DESIGN, "module a\n", 1);
    most(test, DESIGNFORM_DESIGN, "outside a\n", 8);
    most(test, DESIGNFORM_DESIGN, "screen a#\n", 32);
    most(test, DESIGNFORM_DESIGN, "switch a#\n", 1);
    most(test, DESIGNFORM_DESIGN, "skeleton\n", 1);
    most(test, DESIGNFORM_DESIGN, "folder a#\n", 32);
    most(test, DESIGNFORM_DESIGN, "rule R# a\n", 64);
    most(test, DESIGNFORM_CARD, "where a\n", 16);
    most(test, DESIGNFORM_CARD, "done a\n", 16);
    most(test, DESIGNFORM_CARD, "not a\n", 16);
    most(test, DESIGNFORM_CARD, "needs a\n", 16);
    most(test, DESIGNFORM_SET, "file a# " HASH " 4294967295\n", 512);
}

static void t_one_of_each_single_line(ctest_t *test) {
    designform_start(&made, DESIGNFORM_CARD);
    more("name b\n");
    refuses(test, DESIGNFORM_TOO_MANY, 5, 1);
    designform_start(&made, DESIGNFORM_CARD);
    more("goal b\n");
    refuses(test, DESIGNFORM_TOO_MANY, 5, 1);
    designform_start(&made, DESIGNFORM_DESIGN);
    more("one person yes\n");
    refuses(test, DESIGNFORM_TOO_MANY, 7, 1);
    designform_start(&made, DESIGNFORM_DESIGN);
    more("risk low a\n");
    refuses(test, DESIGNFORM_TOO_MANY, 7, 1);
}

static void start_tree(uint32_t parts) {
    (void)core_buf_init(&made.buf, made.room, sizeof made.room);
    more("form 1\nkind tree\nname a\ngoal b\none person yes\nfrom " HASH "\npart a " HASH
         " parent none risk low outside no screen no skeleton no goal c\n");
    designform_repeat(&made, "part a# " HASH " parent a risk low outside no screen no skeleton no goal c\n", parts - 1u);
}

static void t_64_parts_in_a_tree_and_not_65(ctest_t *test) {
    start_tree(64);
    reads(test, 4 + 64);
    start_tree(65);
    refuses(test, DESIGNFORM_TOO_MANY, 6 + 65, 1);
}

static void start_analysis(uint32_t steps) {
    (void)core_buf_init(&made.buf, made.room, sizeof made.room);
    more("form 1\nkind analysis\nname a\ngoal b\none person yes\nseen outside no\nchanges event no\nchanges screen no\n"
         "changes rights no\nchanges money no\nchanges data no\n");
    designform_repeat(&made, "release step share #%\n", steps);
}

static void t_16_steps_of_a_release_and_not_17(ctest_t *test) {
    start_analysis(16);
    reads(test, 9 + 16);
    start_analysis(17);
    refuses(test, DESIGNFORM_TOO_MANY, 11 + 17, 1);
}

static void folders_stand_in_order(ctest_t *test, uint32_t count) {
    const designform_line *folder = NULL;
    start_analysis(0);
    designform_repeat(&made, "folder a/b#\n", count);
    reads(test, 9 + count);
    for (uint32_t wanted = 1; wanted <= count; wanted++) {
        uint64_t number = 0;
        folder = designform_next(&form, DESIGNFORM_FOLDER, folder);
        CHECK(test, folder != NULL);
        if (folder == NULL) return;
        CHECK(test, core_str_starts_with(folder->name, core_str_from_cstr("a/b")));
        CHECK(test, core_parse_u64((core_str_t){folder->name.ptr + 3, folder->name.len - 3u}, &number));
        CHECK_EQ_U64(test, number, wanted);
    }
    CHECK(test, designform_next(&form, DESIGNFORM_FOLDER, folder) == NULL);
}

static void t_an_analysis_names_its_folders(ctest_t *test) {
    folders_stand_in_order(test, 0);
    folders_stand_in_order(test, 1);
    folders_stand_in_order(test, 32);
    start_analysis(0);
    designform_repeat(&made, "folder a/b#\n", 33);
    refuses(test, DESIGNFORM_TOO_MANY, 11 + 33, 1);
}

static void t_a_folder_of_an_analysis_has_128_bytes_and_not_129(ctest_t *test) {
    start_analysis(0);
    more("folder ");
    designform_repeat(&made, "a", 128);
    more("\n");
    reads(test, 9 + 1);
    start_analysis(0);
    more("folder ");
    designform_repeat(&made, "a", 129);
    more("\n");
    refuses(test, DESIGNFORM_BAD_PATH, 12, 8);
}

static void start_result(uint32_t rules) {
    (void)core_buf_init(&made.buf, made.room, sizeof made.room);
    more("form 1\nkind result\nname a\ngoal b\nfrom " HASH "\napp none\ncommit " ID "\ntree " ID "\n");
    designform_repeat(&made, "rule R# not checked a\n", rules);
}

static void t_64_rules_in_a_result_and_not_65(ctest_t *test) {
    start_result(64);
    reads(test, 6 + 64);
    start_result(65);
    refuses(test, DESIGNFORM_TOO_MANY, 8 + 65, 1);
}

static void t_one_of_each_single_line_of_a_program(ctest_t *test) {
    static const char *const lines[] = {"from " HASH "\n", "app none\n", "commit " ID "\n", "tree " ID "\n"};
    for (size_t place = 0; place < sizeof lines / sizeof lines[0]; place++) {
        start_result(0);
        more(lines[place]);
        refuses(test, DESIGNFORM_TOO_MANY, 9, 1);
    }
    start_tree(1);
    more("from " HASH "\n");
    refuses(test, DESIGNFORM_TOO_MANY, 8, 1);
    start_analysis(0);
    more("seen outside no\n");
    refuses(test, DESIGNFORM_TOO_MANY, 12, 1);
}

static void start_example(uint32_t given) {
    designform_start(&made, DESIGNFORM_CARD);
    more("rule R1 a\nexample X1 for R1\nwhen a b=1\nthen a b=1\n");
    designform_repeat(&made, "given a# b=1\n", given);
}

static void t_32_examples_with_16_events_each_and_not_one_more(ctest_t *test) {
    designform_start(&made, DESIGNFORM_CARD);
    more("rule R1 a\n");
    designform_repeat(&made, "example X# for R1\nwhen a b=1\nnever a\n", 32);
    reads(test, 2 + 1 + 3 * 32);
    more("example X33 for R1\n");
    refuses(test, DESIGNFORM_TOO_MANY, 5 + 3 * 32 + 1, 1);
    start_example(14);
    reads(test, 2 + 2 + 16);
    start_example(15);
    refuses(test, DESIGNFORM_TOO_MANY, 6 + 17, 1);
}

static void t_32_fields_an_event_and_not_33(ctest_t *test) {
    designform_start(&made, DESIGNFORM_DESIGN);
    more("event a draft b:u8");
    designform_repeat(&made, " b#:u8", 31);
    more("\n");
    reads(test, DESIGN_LINES - 1);
    core_buf_truncate(&made.buf, core_buf_len(&made.buf) - 1u);
    more(" c:u8\n");
    refuses(test, DESIGNFORM_TOO_MANY, 7, 15 + 4 + 9 * 6 + 22 * 7 + 1);
}

static void sized(designform_kind kind, const char *head, uint32_t length, const char *tail) {
    designform_start(&made, kind);
    more(head);
    designform_repeat(&made, "a", length);
    more(tail);
}

static void t_the_length_of_a_name_and_of_a_path(ctest_t *test) {
    sized(DESIGNFORM_DESIGN, "screen ", 64, "\n");
    reads(test, DESIGN_LINES - 1);
    sized(DESIGNFORM_DESIGN, "screen ", 65, "\n");
    refuses(test, DESIGNFORM_BAD_NAME, 7, 8);
    sized(DESIGNFORM_DESIGN, "event a draft ", 64, ":u8\n");
    reads(test, DESIGN_LINES - 1);
    sized(DESIGNFORM_DESIGN, "event a draft ", 65, ":u8\n");
    refuses(test, DESIGNFORM_BAD_FIELD, 7, 15);
    sized(DESIGNFORM_DESIGN, "folder ", 128, "\n");
    reads(test, DESIGN_LINES - 1);
    sized(DESIGNFORM_DESIGN, "folder ", 129, "\n");
    refuses(test, DESIGNFORM_BAD_PATH, 7, 8);
    sized(DESIGNFORM_SET, "file ", 40, " " HASH " 0\n");
    reads(test, SHORT_LINES - 1);
    sized(DESIGNFORM_SET, "file ", 41, " " HASH " 0\n");
    refuses(test, DESIGNFORM_BAD_PATH, 5, 6);
}

static void t_the_largest_numbers(ctest_t *test) {
    sized(DESIGNFORM_CARD, "rule R9999 a", 0, "\n");
    reads(test, SHORT_LINES - 1);
    sized(DESIGNFORM_CARD, "rule R10000 a", 0, "\n");
    refuses(test, DESIGNFORM_BAD_NUMBER, 5, 6);
    sized(DESIGNFORM_SET, "file a " HASH " 4294967296", 0, "\n");
    refuses(test, DESIGNFORM_BAD_NUMBER, 5, 73);
}

static void t_65536_bytes_and_not_one_more(ctest_t *test) {
    static const uint32_t head = sizeof "form 1\nkind card\nname a\ngoal b\nnot " - 1u;
    sized(DESIGNFORM_CARD, "not ", DESIGNFORM_BYTES - head - 1u, "\n");
    CHECK_EQ_U64(test, core_buf_len(&made.buf), DESIGNFORM_BYTES);
    reads(test, SHORT_LINES - 1);
    sized(DESIGNFORM_CARD, "not ", DESIGNFORM_BYTES - head, "\n");
    refuses(test, DESIGNFORM_BAD_SIZE, 0, 0);
}

static void t_a_design_with_every_line_it_may_have_is_read(ctest_t *test) {
    designform_start(&made, DESIGNFORM_DESIGN);
    more("switch a\nskeleton\n");
    designform_repeat(&made, "in a from b#\nout a to b#\non a# gives b\nrule R# a\n", 64);
    designform_repeat(&made, "event a# draft b:u8\n", 128);
    designform_repeat(&made, "child a#\nscreen a#\nfolder a#\nexample X# for R1\n"
                      "given a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\n"
                      "given a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\ngiven a b=1\nwhen a b=1\nthen a b=1\n", 32);
    designform_repeat(&made, "keeps a\nlimit a\n", 16);
    designform_repeat(&made, "outside a\n", 8);
    reads(test, DESIGNFORM_LINES - 1);
}

CTEST_SUITE("designform_limit", {"as_many_lines_as_allowed_and_one_more", t_as_many_lines_as_allowed_and_one_more},
            {"one_of_each_single_line", t_one_of_each_single_line},
            {"64_parts_in_a_tree_and_not_65", t_64_parts_in_a_tree_and_not_65},
            {"16_steps_of_a_release_and_not_17", t_16_steps_of_a_release_and_not_17},
            {"an_analysis_names_its_folders", t_an_analysis_names_its_folders},
            {"a_folder_of_an_analysis_has_128_bytes_and_not_129", t_a_folder_of_an_analysis_has_128_bytes_and_not_129},
            {"64_rules_in_a_result_and_not_65", t_64_rules_in_a_result_and_not_65},
            {"one_of_each_single_line_of_a_program", t_one_of_each_single_line_of_a_program},
            {"32_examples_with_16_events_each_and_not_one_more", t_32_examples_with_16_events_each_and_not_one_more},
            {"32_fields_an_event_and_not_33", t_32_fields_an_event_and_not_33},
            {"the_length_of_a_name_and_of_a_path", t_the_length_of_a_name_and_of_a_path},
            {"the_largest_numbers", t_the_largest_numbers},
            {"65536_bytes_and_not_one_more", t_65536_bytes_and_not_one_more},
            {"a_design_with_every_line_it_may_have_is_read", t_a_design_with_every_line_it_may_have_is_read})
