#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxargs/boxargs.h"

static boxargs_versions versions;

static boxargs_refusal judged(const char *text) {
    return boxargs_version(core_str_from_cstr(text), &versions);
}

static void numbers(ctest_t *test, const uint64_t found[BOXARGS_VERSION_PARTS]) {
    static const uint64_t smallest[BOXARGS_VERSION_PARTS] = {0, 13, 1};
    CHECK_EQ_MEM(test, versions.found, sizeof versions.found, found, sizeof versions.found);
    CHECK_EQ_MEM(test, versions.smallest, sizeof versions.smallest, smallest, sizeof smallest);
}

static void t_an_older_box_program_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, judged("bubblewrap 0.9.0\n"), BOXARGS_OLD_PROGRAM);
    numbers(test, (const uint64_t[]){0, 9, 0});
    CHECK_EQ_U64(test, judged("bubblewrap 0.11.1\n"), BOXARGS_OLD_PROGRAM);
    numbers(test, (const uint64_t[]){0, 11, 1});
    CHECK_EQ_U64(test, judged("bubblewrap 0.13.0\n"), BOXARGS_OLD_PROGRAM);
    numbers(test, (const uint64_t[]){0, 13, 0});
    CHECK_EQ_U64(test, judged("bubblewrap 0.12.9\n"), BOXARGS_OLD_PROGRAM);
}

static void t_the_smallest_version_and_newer_ones_are_fine(ctest_t *test) {
    CHECK_EQ_U64(test, judged("bubblewrap 0.13.1\n"), BOXARGS_FINE);
    numbers(test, (const uint64_t[]){0, 13, 1});
    CHECK_EQ_U64(test, judged("bubblewrap 0.13.10"), BOXARGS_FINE);
    CHECK_EQ_U64(test, judged("bubblewrap 0.14.0\n"), BOXARGS_FINE);
    CHECK_EQ_U64(test, judged("bubblewrap 0.100.0\n"), BOXARGS_FINE);
    CHECK_EQ_U64(test, judged("bubblewrap 1.0.0\n"), BOXARGS_FINE);
    numbers(test, (const uint64_t[]){1, 0, 0});
}

static void t_a_text_without_a_version_is_refused(ctest_t *test) {
    static const char *const texts[] = {
        "", "\n", "bubblewrap", "bubblewrap ", "bubblewrap \n", "bubblewrap unknown\n", "bubblewrap 0.13\n", "bubblewrap 0.13.1.1\n",
        "bubblewrap 0.13.\n", "bubblewrap .13.1\n", "bubblewrap 0.13.1-rc1\n", "bubblewrap 0.13.-1\n", "bubblewrap  0.13.1\n",
        "bubblewrap 0.13.1 \n", "bubblewrap 0.13.1\n\n", "bubblewrap 0.13.1\nmore", "Bubblewrap 0.13.1\n", "crun 1.32.0\n", "0.13.1\n",
        "bubblewrap 1.18446744073709551616.0\n",
    };
    for (size_t place = 0; place < sizeof texts / sizeof texts[0]; place++) {
        CHECK_EQ_STR(test, judged(texts[place]) == BOXARGS_NO_VERSION ? "" : texts[place], "");
        numbers(test, (const uint64_t[]){0, 0, 0});
    }
}

CTEST_SUITE("boxargs_version", {"an_older_box_program_is_refused", t_an_older_box_program_is_refused},
            {"the_smallest_version_and_newer_ones_are_fine", t_the_smallest_version_and_newer_ones_are_fine},
            {"a_text_without_a_version_is_refused", t_a_text_without_a_version_is_refused})
