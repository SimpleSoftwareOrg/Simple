#include "ctest/ctest.h"
#include "lib/ds/testsgone/tests/testsgone_kit.h"

enum { NOBODY_KNOWS = 4, READERS = 5, ALL = 4, WRONG_FOLDERS = 8 };

#define FOLDER "lib/ds/alpha"
#define MISSING TESTSGONE_KIT_N1 "x"
#define TWICE(TEXT) TEXT " " TEXT
#define FOUR_TIMES(TEXT) TWICE(TEXT) " " TWICE(TEXT)
#define SIXTEEN_TIMES(TEXT) FOUR_TIMES(TEXT) " " FOUR_TIMES(TEXT) " " FOUR_TIMES(TEXT) " " FOUR_TIMES(TEXT)

typedef struct reader_row {
    uint32_t writer;
    uint32_t reader;
    bool agrees;
    testsgone_reason reason;
} reader_row;

static testsgone_kit g_kit;

static testsgone_word *say_new(testsgone_kind kind, const char *names) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_NEW);
    testsgone_word *word = testsgone_kit_say(&g_kit, TESTSGONE_KIT_A2, kind);
    word->names = (testsgone_list){g_kit.names, testsgone_kit_fill(g_kit.names, names)};
    return word;
}

static void say_folder(const char *test, const char *folder, bool is_gone) {
    testsgone_word *word = testsgone_kit_say(&g_kit, test, TESTSGONE_GONE);
    word->folder = core_str_from_cstr(folder);
    word->folder_is_gone = is_gone;
}

static void check_good(ctest_t *test, uint32_t gone) {
    testsgone_report report = testsgone_kit_look(&g_kit);
    CHECK_EQ_U64(test, report.rc, TESTSGONE_LOOKED);
    CHECK_EQ_U64(test, report.gone, gone);
    CHECK_EQ_U64(test, report.refused, 0);
}

static void check_refused(ctest_t *test, testsgone_reason reason) {
    testsgone_report report = testsgone_kit_look(&g_kit);
    CHECK_EQ_U64(test, report.rc, TESTSGONE_LOOKED);
    CHECK_EQ_U64(test, report.gone, 1);
    CHECK_EQ_U64(test, report.refused, 1);
    CHECK_EQ_U64(test, g_kit.findings[0].test, 1);
    CHECK_EQ_U64(test, g_kit.findings[0].reason, reason);
}

static void check_all_refused(ctest_t *test, uint32_t gone, testsgone_reason reason) {
    testsgone_report report = testsgone_kit_look(&g_kit);
    CHECK_EQ_U64(test, report.rc, TESTSGONE_LOOKED);
    CHECK_EQ_U64(test, report.gone, gone);
    CHECK_EQ_U64(test, report.refused, gone);
    for (uint32_t index = 0; index < gone; index++) {
        CHECK_EQ_U64(test, g_kit.findings[index].test, index);
        CHECK_EQ_U64(test, g_kit.findings[index].reason, reason);
    }
}

static void begin_alpha_gone(const char *folder, bool is_gone) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_B1 " " TESTSGONE_KIT_B2 " " TESTSGONE_KIT_N1);
    say_folder(TESTSGONE_KIT_A1, folder, is_gone);
    say_folder(TESTSGONE_KIT_A2, folder, is_gone);
}

static void begin_all_gone(const char *after) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, after);
    say_folder(TESTSGONE_KIT_A1, "lib/ds", true);
    say_folder(TESTSGONE_KIT_A2, "lib/ds", true);
    say_folder(TESTSGONE_KIT_B1, "lib/ds", true);
    say_folder(TESTSGONE_KIT_B2, "lib/ds", true);
}

static void t_a_moved_test_is_explained(ctest_t *test) {
    say_new(TESTSGONE_MOVED, TESTSGONE_KIT_N1);
    check_good(test, 1);
}

static void t_moved_to_a_test_that_was_there_before_is_refused(ctest_t *test) {
    say_new(TESTSGONE_MOVED, TESTSGONE_KIT_B1);
    check_refused(test, TESTSGONE_NEW_IS_OLD);
}

static void t_the_new_test_must_exist(ctest_t *test) {
    say_new(TESTSGONE_MOVED, MISSING);
    check_refused(test, TESTSGONE_NEW_MISSING);
    say_new(TESTSGONE_MOVED, TESTSGONE_KIT_A2);
    check_refused(test, TESTSGONE_NEW_MISSING);
    say_new(TESTSGONE_REPLACED, TESTSGONE_KIT_B1 " " MISSING);
    check_refused(test, TESTSGONE_NEW_MISSING);
}

static void t_the_number_of_names_fits_the_kind(ctest_t *test) {
    say_new(TESTSGONE_MOVED, "");
    check_refused(test, TESTSGONE_WRONG_COUNT);
    say_new(TESTSGONE_MOVED, TWICE(TESTSGONE_KIT_N1));
    check_refused(test, TESTSGONE_WRONG_COUNT);
    say_new(TESTSGONE_REPLACED, "");
    check_refused(test, TESTSGONE_WRONG_COUNT);
    say_new(TESTSGONE_REPLACED, SIXTEEN_TIMES(TESTSGONE_KIT_B1) " " TESTSGONE_KIT_B1);
    check_refused(test, TESTSGONE_WRONG_COUNT);
    say_new(TESTSGONE_REPLACED, SIXTEEN_TIMES(TESTSGONE_KIT_B1));
    check_good(test, 1);
}

static void t_replaced_may_name_a_test_that_was_there(ctest_t *test) {
    say_new(TESTSGONE_REPLACED, TESTSGONE_KIT_B1);
    check_good(test, 1);
}

static void t_a_kind_nobody_knows_is_refused(ctest_t *test) {
    say_new(TESTSGONE_NO_KIND, TESTSGONE_KIT_N1);
    check_refused(test, TESTSGONE_UNKNOWN_KIND);
    say_new((testsgone_kind)NOBODY_KNOWS, TESTSGONE_KIT_N1);
    check_refused(test, TESTSGONE_UNKNOWN_KIND);
}

static void t_a_reader_of_the_same_model_does_not_count(ctest_t *test) {
    say_new(TESTSGONE_MOVED, TESTSGONE_KIT_N1)->reader_model = 1;
    check_refused(test, TESTSGONE_SAME_MODEL);
}

static void t_the_reader_must_agree_and_be_known(ctest_t *test) {
    static const reader_row rows[READERS] = {
        {1, 2, false, TESTSGONE_NOT_AGREED},   {1, 0, true, TESTSGONE_MODEL_UNKNOWN}, {0, 2, true, TESTSGONE_MODEL_UNKNOWN},
        {0, 0, true, TESTSGONE_MODEL_UNKNOWN}, {1, 1, false, TESTSGONE_NOT_AGREED},
    };
    for (uint32_t index = 0; index < READERS; index++) {
        testsgone_word *word = say_new(TESTSGONE_MOVED, TESTSGONE_KIT_N1);
        word->reader_model = rows[index].reader;
        word->reader_agrees = rows[index].agrees;
        g_kit.change.writer_model = rows[index].writer;
        check_refused(test, rows[index].reason);
    }
}

static void t_the_explanation_is_judged_before_the_reader(ctest_t *test) {
    testsgone_word *word = say_new(TESTSGONE_MOVED, TESTSGONE_KIT_B1);
    word->reader_model = 1;
    word->reader_agrees = false;
    check_refused(test, TESTSGONE_NEW_IS_OLD);
}

static void t_gone_with_a_folder_that_still_exists_is_refused(ctest_t *test) {
    testsgone_kit_begin(&g_kit, TESTSGONE_KIT_OLD, TESTSGONE_KIT_NEW);
    say_folder(TESTSGONE_KIT_A2, FOLDER, true);
    check_refused(test, TESTSGONE_FOLDER_STANDS);
    begin_alpha_gone(FOLDER, true);
    check_good(test, 2);
    begin_alpha_gone(FOLDER, false);
    check_all_refused(test, 2, TESTSGONE_FOLDER_STANDS);
    begin_alpha_gone("lib/ds", true);
    check_all_refused(test, 2, TESTSGONE_FOLDER_STANDS);
    begin_alpha_gone("lib", true);
    check_all_refused(test, 2, TESTSGONE_FOLDER_STANDS);
}

static void t_the_folder_must_be_the_one_of_the_test(ctest_t *test) {
    static const char *const folders[WRONG_FOLDERS] = {
        "lib/ds/alph", "lib/ds/beta", "", FOLDER ":order_test", FOLDER "/", FOLDER ":", "ds/alpha", FOLDER ":order_test/more",
    };
    for (uint32_t index = 0; index < WRONG_FOLDERS; index++) {
        begin_alpha_gone(folders[index], true);
        check_all_refused(test, 2, TESTSGONE_OTHER_FOLDER);
    }
}

static void check_odd_folder(ctest_t *test, const char *before, const char *folder) {
    testsgone_kit_begin(&g_kit, before, "");
    say_folder(before, folder, true);
    check_all_refused(test, 1, TESTSGONE_OTHER_FOLDER);
}

static void t_a_text_that_is_no_folder_never_fits(ctest_t *test) {
    check_odd_folder(test, ":root_test#first", "");
    check_odd_folder(test, "//lib/ds/alpha:order_test#first", "/");
    check_odd_folder(test, "lib/ds/alpha:order/deep_test#first", "lib/ds/alpha:order");
}

static void t_a_folder_is_searched_with_both_marks(ctest_t *test) {
    begin_all_gone("lib/d:x_test#a lib/ds-more:x_test#a lib/ds0:x_test#a lib/dsa:x_test#a");
    check_good(test, ALL);
    begin_all_gone("lib/ds-more:x_test#a lib/ds0:x_test#a lib/ds:x_test#a");
    check_all_refused(test, ALL, TESTSGONE_FOLDER_STANDS);
    begin_all_gone("lib/ds-more:x_test#a lib/ds/new:x_test#a lib/ds0:x_test#a");
    check_all_refused(test, ALL, TESTSGONE_FOLDER_STANDS);
}

CTEST_SUITE("testsgone_word",
            {"a_moved_test_is_explained", t_a_moved_test_is_explained},
            {"moved_to_a_test_that_was_there_before_is_refused", t_moved_to_a_test_that_was_there_before_is_refused},
            {"the_new_test_must_exist", t_the_new_test_must_exist},
            {"the_number_of_names_fits_the_kind", t_the_number_of_names_fits_the_kind},
            {"replaced_may_name_a_test_that_was_there", t_replaced_may_name_a_test_that_was_there},
            {"a_kind_nobody_knows_is_refused", t_a_kind_nobody_knows_is_refused},
            {"a_reader_of_the_same_model_does_not_count", t_a_reader_of_the_same_model_does_not_count},
            {"the_reader_must_agree_and_be_known", t_the_reader_must_agree_and_be_known},
            {"the_explanation_is_judged_before_the_reader", t_the_explanation_is_judged_before_the_reader},
            {"gone_with_a_folder_that_still_exists_is_refused", t_gone_with_a_folder_that_still_exists_is_refused},
            {"the_folder_must_be_the_one_of_the_test", t_the_folder_must_be_the_one_of_the_test},
            {"a_text_that_is_no_folder_never_fits", t_a_text_that_is_no_folder_never_fits},
            {"a_folder_is_searched_with_both_marks", t_a_folder_is_searched_with_both_marks})
