#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/madefiles/madefiles.h"

#define FOLDER_LINE "gen/\t//gen:all\n"
#define HAND_LINE "gen/notes.md\t-\n"

enum { LISTED = 4, NAME_ROOM = 8, LINE_ROOM = 32, TEXT_ROOM = 8192, DIRTY = 0x5A, LONG_ROOM = MADEFILES_PATH_MOST + 1 };

static const char g_usual[] = "docs/list.md\t//docs:list\n" FOLDER_LINE HAND_LINE "gen/wire/\t//gen:wire\n";

static madefiles_table g_table;
static madefiles_answer g_answer;
static core_str_t g_paths[MADEFILES_LINES];
static char g_names[MADEFILES_LINES][NAME_ROOM];
static char g_text[TEXT_ROOM];
static char g_long[LONG_ROOM];

static void use_table(ctest_t *test, const char *text) {
    CHECK_EQ_U64(test, madefiles_read(core_str_from_cstr(text), &g_table).fault, MADEFILES_GOOD);
}

static void sort(const core_str_t *paths, uint32_t count) {
    memset(&g_answer, DIRTY, sizeof g_answer);
    madefiles_sort(&g_table, paths, count, &g_answer);
}

static void sort_list(const char *const *list) {
    uint32_t count = 0;
    while (count < LISTED && list[count] != NULL) {
        g_paths[count] = core_str_from_cstr(list[count]);
        count++;
    }
    sort(g_paths, count);
}

static void check_no_targets(ctest_t *test) {
    CHECK_EQ_U64(test, g_answer.count, 0);
    for (uint32_t index = 0; index < MADEFILES_LINES; index++) {
        CHECK(test, g_answer.targets[index].len == 0);
    }
}

static void check_real(ctest_t *test, const char *path) {
    CHECK_EQ_U64(test, g_answer.kind, MADEFILES_REAL);
    CHECK(test, core_str_eq(g_answer.real, core_str_from_cstr(path)));
    check_no_targets(test);
}

static void check_made(ctest_t *test, const char *const *targets) {
    uint32_t count = 0;
    CHECK_EQ_U64(test, g_answer.kind, MADEFILES_ALL_MADE);
    CHECK_EQ_U64(test, g_answer.real.len, 0);
    while (count < LISTED && targets[count] != NULL) {
        CHECK(test, core_str_eq(g_answer.targets[count], core_str_from_cstr(targets[count])));
        count++;
    }
    CHECK_EQ_U64(test, g_answer.count, count);
}

static void one_is_real(ctest_t *test, const char *path) {
    sort_list((const char *const[]){path, NULL});
    check_real(test, path);
}

static void one_is_made(ctest_t *test, const char *path, const char *target) {
    sort_list((const char *const[]){path, NULL});
    check_made(test, (const char *const[]){target, NULL});
}

static core_str_t long_path(size_t length) {
    memset(g_long, 'a', sizeof g_long);
    memcpy(g_long, "gen/", 4);
    return (core_str_t){g_long, length};
}

static void t_no_conflict_is_none(ctest_t *test) {
    use_table(test, g_usual);
    sort(NULL, 0);
    CHECK_EQ_U64(test, g_answer.kind, MADEFILES_NONE);
    CHECK_EQ_U64(test, g_answer.real.len, 0);
    check_no_targets(test);
}

static void t_all_made_names_each_target_once(ctest_t *test) {
    use_table(test, g_usual);
    sort_list((const char *const[]){"gen/a.c", "gen/b.c", NULL});
    check_made(test, (const char *const[]){"//gen:all", NULL});
    sort_list((const char *const[]){"gen/wire/x.c", "gen/a.c", "docs/list.md", "gen/deep/b.c"});
    check_made(test, (const char *const[]){"//gen:wire", "//gen:all", "//docs:list", NULL});
}

static void t_one_real_conflict_between_made_ones(ctest_t *test) {
    use_table(test, g_usual);
    sort_list((const char *const[]){"gen/a.c", "src/main.c", "gen/b.c", NULL});
    check_real(test, "src/main.c");
}

static void t_the_first_real_one_is_named(ctest_t *test) {
    use_table(test, g_usual);
    sort_list((const char *const[]){"gen/a.c", "gen/notes.md", "src/main.c", NULL});
    check_real(test, "gen/notes.md");
}

static void t_a_hand_written_file_in_a_made_folder_is_a_real_conflict(ctest_t *test) {
    static const char *const orders[] = {FOLDER_LINE HAND_LINE, HAND_LINE FOLDER_LINE};
    for (size_t index = 0; index < sizeof orders / sizeof orders[0]; index++) {
        use_table(test, orders[index]);
        one_is_real(test, "gen/notes.md");
        one_is_made(test, "gen/x", "//gen:all");
    }
}

static void t_the_longer_folder_wins(ctest_t *test) {
    use_table(test, g_usual);
    one_is_made(test, "gen/wire/x.c", "//gen:wire");
    one_is_made(test, "gen/wire", "//gen:all");
}

static void t_a_name_that_only_begins_alike_is_real(ctest_t *test) {
    use_table(test, g_usual);
    one_is_real(test, "gen");
    one_is_real(test, "generated.c");
    one_is_real(test, "docs/list.mdx");
    one_is_real(test, "docs/list.md/x");
}

static void t_a_path_that_leaves_the_folder_is_real(ctest_t *test) {
    static const char *const paths[] = {"gen/../src/main.c", "gen//a.c", "gen/", "", "gen/a\tb"};
    use_table(test, g_usual);
    for (size_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        one_is_real(test, paths[index]);
    }
    g_paths[0] = long_path(MADEFILES_PATH_MOST + 1);
    sort(g_paths, 1);
    CHECK_EQ_U64(test, g_answer.kind, MADEFILES_REAL);
    CHECK(test, core_str_eq(g_answer.real, g_paths[0]));
    check_no_targets(test);
}

static void t_a_long_or_unusual_path_is_made(ctest_t *test) {
    use_table(test, g_usual);
    g_paths[0] = long_path(MADEFILES_PATH_MOST);
    sort(g_paths, 1);
    check_made(test, (const char *const[]){"//gen:all", NULL});
    one_is_made(test, "gen/a b.c", "//gen:all");
    one_is_made(test, "gen/\xD0\xB6.c", "//gen:all");
}

static void t_every_line_may_be_needed(ctest_t *test) {
    size_t used = 0;
    for (uint32_t number = 0; number < MADEFILES_LINES; number++) {
        char line[LINE_ROOM];
        (void)snprintf(g_names[number], NAME_ROOM, "f%u", number);
        (void)snprintf(line, sizeof line, "f%u\t//x:t%u\n", number, number);
        memcpy(g_text + used, line, strlen(line) + 1u);
        used += strlen(line);
        g_paths[number] = core_str_from_cstr(g_names[number]);
    }
    use_table(test, g_text);
    sort(g_paths, MADEFILES_LINES);
    CHECK_EQ_U64(test, g_answer.kind, MADEFILES_ALL_MADE);
    CHECK_EQ_U64(test, g_answer.count, MADEFILES_LINES);
    CHECK(test, core_str_eq(g_answer.targets[MADEFILES_LINES - 1], core_str_from_cstr("//x:t255")));
}

static void t_an_empty_table_makes_everything_real(ctest_t *test) {
    use_table(test, "");
    one_is_real(test, "a");
}

CTEST_SUITE("madefiles_sort",
            {"no_conflict_is_none", t_no_conflict_is_none},
            {"all_made_names_each_target_once", t_all_made_names_each_target_once},
            {"one_real_conflict_between_made_ones", t_one_real_conflict_between_made_ones},
            {"the_first_real_one_is_named", t_the_first_real_one_is_named},
            {"a_hand_written_file_in_a_made_folder_is_a_real_conflict",
             t_a_hand_written_file_in_a_made_folder_is_a_real_conflict},
            {"the_longer_folder_wins", t_the_longer_folder_wins},
            {"a_name_that_only_begins_alike_is_real", t_a_name_that_only_begins_alike_is_real},
            {"a_path_that_leaves_the_folder_is_real", t_a_path_that_leaves_the_folder_is_real},
            {"a_long_or_unusual_path_is_made", t_a_long_or_unusual_path_is_made},
            {"every_line_may_be_needed", t_every_line_may_be_needed},
            {"an_empty_table_makes_everything_real", t_an_empty_table_makes_everything_real})
