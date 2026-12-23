#include <string.h>

#include "apps/factory/out/factory_out.h"
#include "ctest/ctest.h"

enum { OPT_WORDS = 14 };

static fout_options_t opt_got;

static void opt_fill_base(char **argv) {
    static char *const base[OPT_WORDS] = {
        "factory-out", "--socket", "/run/fake/out.sock", "--log", "/run/fake/door.log", "--most", "500", "--",
        "/usr/bin/door", "--key", "--", "/usr/bin/docker", "run", "--"
    };
    memcpy(argv, base, sizeof base);
}

static bool opt_with(int32_t place, char *word) {
    char *argv[OPT_WORDS];
    opt_fill_base(argv);
    argv[place] = word;
    return fout_options_read(OPT_WORDS, argv, &opt_got);
}

static void opt_valid(ctest_t *test) {
    char *argv[OPT_WORDS];
    opt_fill_base(argv);
    CHECK(test, fout_options_read(OPT_WORDS, argv, &opt_got));
    CHECK_EQ_STR(test, opt_got.socket_path, "/run/fake/out.sock");
    CHECK_EQ_STR(test, opt_got.log_path, "/run/fake/door.log");
    CHECK_EQ_U64(test, opt_got.most, 500u);
    CHECK_EQ_STR(test, opt_got.each_argv[0], "/usr/bin/door");
    CHECK_EQ_STR(test, opt_got.each_argv[1], "--key");
    CHECK(test, opt_got.each_argv[2] == NULL);
    CHECK_EQ_I64(test, opt_got.program_argc, 3);
    CHECK_EQ_STR(test, opt_got.program_argv[0], "/usr/bin/docker");
    CHECK_EQ_STR(test, opt_got.program_argv[2], "--");
}

static void opt_missing_counts(ctest_t *test) {
    char *argv[OPT_WORDS];
    opt_fill_base(argv);
    CHECK(test, fout_options_read(12, argv, &opt_got));
    for (int32_t count = 0; count < 12; count++) {
        CHECK(test, !fout_options_read(count, argv, &opt_got));
    }
    CHECK(test, !fout_options_read(OPT_WORDS, NULL, &opt_got));
    CHECK(test, !fout_options_read(OPT_WORDS, argv, NULL));
}

static void opt_bad_flags(ctest_t *test) {
    static const int32_t places[4] = {1, 3, 5, 7};
    for (size_t idx = 0; idx < 4u; idx++) {
        CHECK(test, !opt_with(places[idx], "--other"));
        CHECK(test, !opt_with(places[idx], NULL));
    }
    CHECK(test, !opt_with(1, "--log"));
    CHECK(test, !opt_with(8, "--"));
}

static void opt_relative_paths(ctest_t *test) {
    static const int32_t places[4] = {2, 4, 8, 11};
    for (size_t idx = 0; idx < 4u; idx++) {
        CHECK(test, !opt_with(places[idx], "relative/path"));
        CHECK(test, !opt_with(places[idx], ""));
        CHECK(test, !opt_with(places[idx], NULL));
    }
}

static void opt_most_is_a_plain_number(ctest_t *test) {
    CHECK(test, opt_with(6, "1"));
    CHECK(test, opt_with(6, "1000000") && opt_got.most == 1000000u);
    CHECK(test, !opt_with(6, "1000001"));
    CHECK(test, !opt_with(6, "0"));
    CHECK(test, !opt_with(6, "05"));
    CHECK(test, !opt_with(6, "-1"));
    CHECK(test, !opt_with(6, "5x"));
    CHECK(test, !opt_with(6, ""));
    CHECK(test, !opt_with(6, "18446744073709551617"));
}

static void opt_socket_lengths(ctest_t *test) {
    static char exact[108];
    static char longer[109];
    memset(exact, 'a', 107u);
    exact[0] = '/';
    memset(longer, 'b', 108u);
    longer[0] = '/';
    CHECK(test, opt_with(2, exact));
    CHECK(test, !opt_with(2, longer));
}

static bool opt_read_long(int32_t each, int32_t program) {
    static char *words[320];
    opt_fill_base(words);
    for (int32_t idx = 9; idx < 8 + each + 1 + program; idx++) {
        words[idx] = "word";
    }
    words[8 + each] = "--";
    words[8 + each + 1] = "/usr/bin/docker";
    return fout_options_read(8 + each + 1 + program, words, &opt_got);
}

static void opt_word_limits(ctest_t *test) {
    CHECK(test, opt_read_long(16, 256));
    CHECK_EQ_I64(test, opt_got.program_argc, 256);
    CHECK(test, opt_got.each_argv[15] != NULL && opt_got.each_argv[16] == NULL);
    CHECK(test, !opt_read_long(17, 1));
    CHECK(test, !opt_read_long(1, 257));
}

CTEST_SUITE("out_options",
    {"valid", opt_valid},
    {"missing_counts", opt_missing_counts},
    {"bad_flags", opt_bad_flags},
    {"relative_paths", opt_relative_paths},
    {"most_is_a_plain_number", opt_most_is_a_plain_number},
    {"socket_lengths", opt_socket_lengths},
    {"word_limits", opt_word_limits})
