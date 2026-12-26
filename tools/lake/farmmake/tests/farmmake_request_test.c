#include "ctest/ctest.h"
#include "tools/lake/farmmake/tests/farmmake_kit.h"

enum { WORDS = 7 };

typedef struct request_case {
    char *words[WORDS];
    farmmake_request wanted;
} request_case;

static bool accepts(char *const *words, farmmake_request *request) {
    int count = 0;
    while (words[count] != NULL) count++;
    return farmmake_request_of(count, words, request);
}

static void t_commands_are_understood(ctest_t *test) {
    static const request_case cases[] = {
        {{"farmmake", "machines", "twenty"}, {20, FARMMAKE_MACHINE_FILE, 20, 0, 0, 0}},
        {{"farmmake", "machines", "7", "3"}, {7, FARMMAKE_MACHINE_FILE, 3, 0, 0, 0}},
        {{"farmmake", "classes", "0", "64"}, {0, FARMMAKE_CLASS_FILE, 0, 64, 0, 0}},
        {{"farmmake", "day", "18446744073709551615", "65536", "64"}, {UINT64_MAX, FARMMAKE_JOB_FILE, 0, 64, 65536, 0}},
        {{"farmmake", "day", "1", "2", "3", "100"}, {1, FARMMAKE_JOB_FILE, 0, 3, 2, 100}},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const farmmake_request *wanted = &cases[index].wanted;
        farmmake_request request;
        CHECK(test, accepts(cases[index].words, &request));
        CHECK_EQ_U64(test, request.seed, wanted->seed);
        CHECK_EQ_U64(test, request.file, wanted->file);
        CHECK_EQ_U64(test, request.machines, wanted->machines);
        CHECK_EQ_U64(test, request.classes, wanted->classes);
        CHECK_EQ_U64(test, request.jobs, wanted->jobs);
        CHECK_EQ_U64(test, request.left_out_percent, wanted->left_out_percent);
    }
}

static void t_other_commands_are_refused(ctest_t *test) {
    static char *const cases[][WORDS] = {
        {NULL},
        {"farmmake"},
        {"farmmake", "machines"},
        {"farmmake", "machines", "twenty", "3"},
        {"farmmake", "machines", "1"},
        {"farmmake", "machines", "1", "0"},
        {"farmmake", "machines", "1", "25"},
        {"farmmake", "machines", "1", "-1"},
        {"farmmake", "machines", "1", "4294967297"},
        {"farmmake", "machines", "1", "2", "3"},
        {"farmmake", "machines", "x", "1"},
        {"farmmake", "classes", "1", "65"},
        {"farmmake", "classes", "twenty"},
        {"farmmake", "day", "1", "1"},
        {"farmmake", "day", "1", "0", "1"},
        {"farmmake", "day", "1", "65537", "1"},
        {"farmmake", "day", "1", "1", "65"},
        {"farmmake", "day", "1", "1", "0"},
        {"farmmake", "day", "1", "1", "1", "101"},
        {"farmmake", "day", "1", "1", "1", "1", "1"},
        {"farmmake", "day", "18446744073709551616", "1", "1"},
        {"farmmake", "night", "1", "1", "1"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        farmmake_request request;
        CHECK(test, !accepts(cases[index], &request));
    }
}

typedef struct counted_out {
    uint32_t calls;
    uint32_t refused_from;
} counted_out;

static bool count_call(void *context, const char *text, size_t length) {
    counted_out *counted = context;
    counted->calls++;
    return text[length - 1u] == '\n' && counted->calls < counted->refused_from;
}

static farmmake g_work;

static uint32_t calls_until_refused(ctest_t *test, const farmmake_request *request) {
    counted_out counted = {0, 3};
    farmmake_out out = {&counted, count_call};
    CHECK(test, !farmmake_write(&g_work, request, &out));
    return counted.calls;
}

static void t_limits_write_nothing(ctest_t *test) {
    static const farmmake_request cases[] = {
        {1, FARMMAKE_MACHINE_FILE, 0, 1, 1, 0},   {1, FARMMAKE_MACHINE_FILE, 25, 1, 1, 0}, {1, FARMMAKE_CLASS_FILE, 1, 0, 1, 0},
        {1, FARMMAKE_CLASS_FILE, 1, 65, 1, 0},    {1, FARMMAKE_JOB_FILE, 1, 0, 1, 0},      {1, FARMMAKE_JOB_FILE, 1, 65, 1, 0},
        {1, FARMMAKE_JOB_FILE, 1, 1, 0, 0},       {1, FARMMAKE_JOB_FILE, 1, 1, 65537, 0},  {1, FARMMAKE_JOB_FILE, 1, 1, 1, 101},
        {1, (farmmake_file)9, 1, 1, 1, 0},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) CHECK_EQ_U64(test, calls_until_refused(test, &cases[index]), 0);
}

static void t_a_full_output_ends_the_work(ctest_t *test) {
    farmmake_request machines = farmmake_kit_machines(1, 10);
    farmmake_request classes = farmmake_kit_classes(1, 10);
    farmmake_request day = farmmake_kit_day(1, 10, 1, 0);
    CHECK_EQ_U64(test, calls_until_refused(test, &machines), 3);
    CHECK_EQ_U64(test, calls_until_refused(test, &classes), 3);
    CHECK_EQ_U64(test, calls_until_refused(test, &day), 3);
}

CTEST_SUITE("farmmake_request",
            {"commands_are_understood", t_commands_are_understood},
            {"other_commands_are_refused", t_other_commands_are_refused},
            {"limits_write_nothing", t_limits_write_nothing},
            {"a_full_output_ends_the_work", t_a_full_output_ends_the_work})
