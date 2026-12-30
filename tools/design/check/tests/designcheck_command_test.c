#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/check/tests/designcheck_kit.h"

enum { WORDS_MOST = 5 };

static char word_texts[WORDS_MOST][300];
static char *word_list[WORDS_MOST];
static char edited[4096];
static char exact_out[4096];
static designcheck_call call;

static void add_word(const char *word) {
    (void)snprintf(word_texts[call.count], sizeof word_texts[call.count], "%s", word);
    word_list[call.count] = word_texts[call.count];
    call.count++;
}

static int run_into(const char *flag, const char *value, size_t out_bytes) {
    memset(&call, 0, sizeof call);
    call.words = word_list;
    call.out = out_bytes > 0u ? exact_out : designcheck_kit_out;
    call.out_bytes = out_bytes > 0u ? out_bytes : sizeof designcheck_kit_out;
    add_word("designcheck");
    if (flag != NULL) add_word(flag);
    if (value != NULL) add_word(value);
    add_word(designcheck_kit_dir());
    return designcheck_command(&call, &designcheck_kit_state);
}

static int run_flag(const char *flag, const char *value) {
    return run_into(flag, value, 0u);
}

static bool says(const char *needle) {
    return core_str_find(call.text, core_str_from_cstr(needle)) != CORE_NPOS;
}

static bool begins(const char *start) {
    return core_str_find(call.text, core_str_from_cstr(start)) == 0u;
}

static void check_starts(ctest_t *test, const char *start, bool to_errors) {
    CHECK(test, begins(start));
    CHECK(test, call.to_errors == to_errors);
}

static void write_sound_folder(void) {
    designcheck_kit_write("door.design", designcheck_kit_root_design());
    designcheck_kit_write("entry.design", designcheck_kit_mid_design());
    designcheck_kit_write("book.design", designcheck_kit_leaf_design());
}

static void drop_folder(void) {
    designcheck_kit_drop("analysis.design");
    designcheck_kit_drop("door.design");
    designcheck_kit_drop("entry.design");
    designcheck_kit_drop("book.design");
    designcheck_kit_drop_dir();
}

static void t_a_sound_folder_ends_with_0_for_each_flag(ctest_t *test) {
    CHECK(test, designcheck_kit_make_dir());
    write_sound_folder();
    CHECK_EQ_U64(test, (uint64_t)run_flag(NULL, NULL), 0u);
    check_starts(test, "parts: 3\n", false);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--json", NULL), 0u);
    CHECK_EQ_U64(test, call.text.len, 0u);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--rules", NULL), 0u);
    check_starts(test, "{\"file\":\"book.design\"", false);
    CHECK(test, says("\"rule\":\"R2\""));
    CHECK_EQ_U64(test, (uint64_t)run_flag("--tree", NULL), 0u);
    check_starts(test, "form 1\nkind tree\n", false);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--order", NULL), 0u);
    check_starts(test, "early door.entry.book\nlevel 2 ", false);
    drop_folder();
}

static void t_a_finding_ends_with_1_for_each_flag(ctest_t *test) {
    CHECK(test, designcheck_kit_make_dir());
    write_sound_folder();
    designcheck_kit_write("door.design", designcheck_kit_replace((designcheck_edit_buf){edited, sizeof edited}, designcheck_kit_root_design(),
                                                                 "one person yes", "one person unknown not sure"));
    CHECK_EQ_U64(test, (uint64_t)run_flag(NULL, NULL), 1u);
    check_starts(test, "door.design:5: one_person_unknown: ", false);
    CHECK(test, says("parts: 3\n"));
    CHECK_EQ_U64(test, (uint64_t)run_flag("--json", NULL), 1u);
    check_starts(test, "{\"file\":\"door.design\",\"line\":5,", false);
    CHECK(test, !says("parts: "));
    CHECK_EQ_U64(test, (uint64_t)run_flag("--rules", NULL), 1u);
    check_starts(test, "{\"file\":\"book.design\"", false);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--tree", NULL), 1u);
    check_starts(test, "door.design:5: ", true);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--order", NULL), 1u);
    check_starts(test, "door.design:5: ", true);
    drop_folder();
}

static void t_what_cannot_be_read_ends_with_2_for_each_flag(ctest_t *test) {
    static const char *const flags[] = {NULL, "--json", "--rules", "--tree", "--order"};
    CHECK(test, designcheck_kit_make_dir());
    write_sound_folder();
    designcheck_kit_write("entry.design", core_str_from_cstr("form 1\nkind design\nbad\n"));
    for (size_t index = 0; index < sizeof flags / sizeof flags[0]; index++) {
        CHECK_EQ_U64(test, (uint64_t)run_flag(flags[index], NULL), 2u);
        CHECK(test, says("entry.design:3: unknown_word: "));
        CHECK(test, call.to_errors);
    }
    drop_folder();
    CHECK_EQ_U64(test, (uint64_t)run_flag(NULL, NULL), 2u);
    CHECK(test, says(": unreadable_folder: "));
    CHECK(test, call.to_errors);
}

static void t_a_view_without_a_design_ends_with_2(ctest_t *test) {
    CHECK(test, designcheck_kit_make_dir());
    designcheck_kit_write("analysis.design", designcheck_kit_analysis());
    CHECK_EQ_U64(test, (uint64_t)run_flag("--tree", NULL), 1u);
    designcheck_kit_write("analysis.design", designcheck_kit_replace((designcheck_edit_buf){edited, sizeof edited}, designcheck_kit_analysis(),
                                                                     " good errors=door.refused", ""));
    CHECK_EQ_U64(test, (uint64_t)run_flag("--tree", NULL), 2u);
    check_starts(test, "analysis.design:3: no_design: ", true);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--order", NULL), 2u);
    check_starts(test, "analysis.design:3: no_design: ", true);
    drop_folder();
}

static void t_figures_reach_the_release_check(ctest_t *test) {
    CHECK(test, designcheck_kit_make_dir());
    write_sound_folder();
    designcheck_kit_write("analysis.design", designcheck_kit_analysis());
    CHECK_EQ_U64(test, (uint64_t)run_flag("--figures", "door.other,door.refused"), 0u);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--figures", "door.other"), 1u);
    CHECK(test, begins("analysis.design:12: plan_unknown_figure: "));
    CHECK_EQ_U64(test, (uint64_t)run_flag(NULL, NULL), 1u);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--figures", "door.other,,door.refused"), 2u);
    check_starts(test, "usage: ", true);
    drop_folder();
}

static void t_there_is_room_for_64_figures(ctest_t *test) {
    static char figures[2u * DESIGNCHECK_FIGURES + 2u];
    CHECK(test, designcheck_kit_make_dir());
    write_sound_folder();
    for (size_t index = 0; index < DESIGNCHECK_FIGURES; index++) memcpy(figures + 2u * index, "a,", 2u);
    figures[2u * DESIGNCHECK_FIGURES - 1u] = '\0';
    CHECK_EQ_U64(test, (uint64_t)run_flag("--figures", figures), 0u);
    memcpy(figures + 2u * DESIGNCHECK_FIGURES - 1u, ",a", 3u);
    CHECK_EQ_U64(test, (uint64_t)run_flag("--figures", figures), 2u);
    check_starts(test, "usage: ", true);
    drop_folder();
}

static void t_wrong_words_end_with_2_and_the_usage(ctest_t *test) {
    CHECK(test, designcheck_kit_make_dir());
    CHECK_EQ_U64(test, (uint64_t)run_flag("--jsn", NULL), 2u);
    check_starts(test, "usage: ", true);
    CHECK_EQ_U64(test, (uint64_t)run_flag("one_folder", NULL), 2u);
    check_starts(test, "usage: ", true);
    call.count = 1;
    CHECK_EQ_U64(test, (uint64_t)designcheck_command(&call, &designcheck_kit_state), 2u);
    check_starts(test, "usage: ", true);
    designcheck_kit_drop_dir();
}

static void t_output_above_the_limit_is_said_and_never_silent(ctest_t *test) {
    CHECK(test, designcheck_kit_make_dir());
    write_sound_folder();
    CHECK_EQ_U64(test, (uint64_t)run_flag("--rules", NULL), 0u);
    size_t whole = call.text.len;
    CHECK(test, whole > 0u);
    CHECK(test, whole + 1u <= sizeof exact_out);
    CHECK_EQ_U64(test, (uint64_t)run_into("--rules", NULL, whole + 1u), 0u);
    CHECK_EQ_U64(test, call.text.len, whole);
    CHECK_EQ_U64(test, (uint64_t)run_into("--rules", NULL, whole), 2u);
    check_starts(test, "designcheck: output_too_large: ", true);
    CHECK_EQ_U64(test, (uint64_t)run_into("--tree", NULL, 64u), 2u);
    check_starts(test, "designcheck: output_too_large: ", true);
    drop_folder();
}

CTEST_SUITE("designcheck_command",
            {"a_sound_folder_ends_with_0_for_each_flag", t_a_sound_folder_ends_with_0_for_each_flag},
            {"a_finding_ends_with_1_for_each_flag", t_a_finding_ends_with_1_for_each_flag},
            {"what_cannot_be_read_ends_with_2_for_each_flag", t_what_cannot_be_read_ends_with_2_for_each_flag},
            {"a_view_without_a_design_ends_with_2", t_a_view_without_a_design_ends_with_2},
            {"figures_reach_the_release_check", t_figures_reach_the_release_check},
            {"there_is_room_for_64_figures", t_there_is_room_for_64_figures},
            {"wrong_words_end_with_2_and_the_usage", t_wrong_words_end_with_2_and_the_usage},
            {"output_above_the_limit_is_said_and_never_silent", t_output_above_the_limit_is_said_and_never_silent})
