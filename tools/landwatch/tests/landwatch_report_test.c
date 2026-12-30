#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/landwatch/tests/landwatch_kit.h"

enum { REPORT_BYTES = 4096 };

typedef struct landwatch_calls {
    uint32_t count;
    uint32_t refused;
} landwatch_calls;

static char g_storage[REPORT_BYTES];
static core_buf_t g_report;
static landwatch g_watch;

static bool keep(void *context, const char *text, size_t length) {
    core_buf_put(context, text, length);
    return !core_buf_overflow(context);
}

static bool refuse_one(void *context, const char *text, size_t length) {
    landwatch_calls *calls = context;
    calls->count++;
    return calls->count != calls->refused && text != NULL && length > 0;
}

static const char *report(ctest_t *test) {
    landwatch_out out = {&g_report, keep};
    landwatch_sum sum;
    CHECK(test, landwatch_kit_build(&g_watch));
    CHECK(test, core_buf_init(&g_report, g_storage, sizeof g_storage));
    sum = landwatch_add_up(&g_watch);
    CHECK(test, landwatch_write(&g_watch, &sum, &out));
    return core_buf_cstr(&g_report);
}

static void ends_with(ctest_t *test, const char *text, const char *wanted) {
    size_t length = strlen(text);
    size_t tail = strlen(wanted);
    CHECK(test, length >= tail);
    if (length >= tail) CHECK_EQ_STR(test, text + (length - tail), wanted);
}

static void put_example(void) {
    static const landwatch_kit_told here[] = {{1, "green", 540, "-"}, {2, "green", 600, "-"},
                                              {3, "red", 300, "//lib/a:a_test"}, {4, "red", 200, "//lib/b:b_test"},
                                              {5, "green", 700, "-"}, {6, "green", 650, "-"}, {8, "none", 0, "-"}};
    static const landwatch_kit_told there[] = {{1, "green", 1800, "-"}, {2, "red", 2400, "unit tests one"}, {3, "green", 2000, "-"},
                                               {4, "red", 900, "lint"}, {5, "red", 1700, "lint"},           {7, "green", 1500, "-"}};
    landwatch_kit_begin();
    for (uint32_t index = 0; index < sizeof here / sizeof here[0]; index++) landwatch_kit_line(LANDWATCH_KIT_OURS, &here[index]);
    for (uint32_t index = 0; index < sizeof there / sizeof there[0]; index++) landwatch_kit_line(LANDWATCH_KIT_THEIRS, &there[index]);
    landwatch_kit_reason(3, "our machine", "The disk was full.");
    landwatch_kit_reason(5, "our fault", "The check for names was not asked.");
    landwatch_kit_reason(1, "unsteady", "Not needed.");
}

static void t_the_whole_report(ctest_t *test) {
    static const char wanted[] =
        "answers\tthere green\tthere red\nhere green\t1\t2\nhere red\t1\t1\n"
        "compared\t5\nonly here\t1\nonly there\t1\nwithout an answer\t1\nidle explanations\t1\n"
        "seconds\tmiddle\tlongest\nhere\t540\t700\nthere\t1800\t2400\n"
        "unexplained\tgit:0000000000000000000000000000000000000002\tgreen here, red there\tunit tests one\n"
        "our fault\tgit:0000000000000000000000000000000000000005\tgreen here, red there\tThe check for names was not asked.\n"
        "not reached\n";
    put_example();
    CHECK_EQ_STR(test, report(test), wanted);
}

static void t_three_empty_files_have_no_times(ctest_t *test) {
    static const char wanted[] =
        "answers\tthere green\tthere red\nhere green\t0\t0\nhere red\t0\t0\n"
        "compared\t0\nonly here\t0\nonly there\t0\nwithout an answer\t0\nidle explanations\t0\n"
        "seconds\tmiddle\tlongest\nhere\t-\t-\nthere\t-\t-\nnot reached\n";
    landwatch_kit_begin();
    CHECK_EQ_STR(test, report(test), wanted);
}

static void hundred_equal(void) {
    landwatch_kit_begin();
    landwatch_kit_greens(LANDWATCH_KIT_OURS, 1, 100);
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 1, 100);
}

static void t_the_last_line_is_reached(ctest_t *test) {
    hundred_equal();
    ends_with(test, report(test), "\nthere\t60\t60\nreached\n");
}

static void t_the_first_red_check_is_that_of_the_red_side(ctest_t *test) {
    hundred_equal();
    landwatch_kit_line(LANDWATCH_KIT_OURS, &(landwatch_kit_told){101, "red", 60, "lint"});
    landwatch_kit_greens(LANDWATCH_KIT_THEIRS, 101, 101);
    ends_with(test, report(test),
              "\nthere\t60\t60\nunexplained\tgit:0000000000000000000000000000000000000101\tred here, green there\tlint\nnot reached\n");
}

static void t_a_full_output_ends_the_work(ctest_t *test) {
    landwatch_sum sum;
    put_example();
    CHECK(test, landwatch_kit_build(&g_watch));
    sum = landwatch_add_up(&g_watch);
    for (uint32_t refused = 1; refused <= 14; refused++) {
        landwatch_calls calls = {0, refused};
        CHECK(test, !landwatch_write(&g_watch, &sum, &(landwatch_out){&calls, refuse_one}));
        CHECK_EQ_U64(test, calls.count, refused);
    }
}

CTEST_SUITE("landwatch_report",
            {"the_whole_report", t_the_whole_report},
            {"three_empty_files_have_no_times", t_three_empty_files_have_no_times},
            {"the_last_line_is_reached", t_the_last_line_is_reached},
            {"the_first_red_check_is_that_of_the_red_side", t_the_first_red_check_is_that_of_the_red_side},
            {"a_full_output_ends_the_work", t_a_full_output_ends_the_work})
