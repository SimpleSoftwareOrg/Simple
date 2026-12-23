#include <string.h>

#include "apps/factory/out/factory_out.h"
#include "ctest/ctest.h"

static void opt_fill_base(char *argv[12]) {
    argv[0] = "factory-out";
    argv[1] = "--socket";
    argv[2] = "/run/fake/out.sock";
    argv[3] = "--hosts";
    argv[4] = "/run/fake/hosts";
    argv[5] = "--log";
    argv[6] = "/run/fake/proxy.log";
    argv[7] = "--proxy";
    argv[8] = "/usr/bin/deskproxy";
    argv[9] = "--";
    argv[10] = "/usr/bin/docker";
    argv[11] = "run";
}

static void opt_valid(ctest_t *test) {
    char *argv[12];
    fout_options_t opts;
    opt_fill_base(argv);
    CHECK(test, fout_options_read(12, argv, &opts));
    CHECK_EQ_STR(test, opts.socket_path, "/run/fake/out.sock");
    CHECK_EQ_STR(test, opts.hosts_path, "/run/fake/hosts");
    CHECK_EQ_STR(test, opts.log_path, "/run/fake/proxy.log");
    CHECK_EQ_STR(test, opts.proxy_path, "/usr/bin/deskproxy");
    CHECK_EQ_I64(test, opts.program_argc, 2);
    CHECK_EQ_STR(test, opts.program_argv[0], "/usr/bin/docker");
    CHECK_EQ_STR(test, opts.program_argv[1], "run");
}

static void opt_missing_counts(ctest_t *test) {
    char *argv[12];
    fout_options_t opts;
    opt_fill_base(argv);
    CHECK(test, !fout_options_read(10, argv, &opts));
    CHECK(test, !fout_options_read(9, argv, &opts));
    CHECK(test, !fout_options_read(0, argv, &opts));
    CHECK(test, !fout_options_read(12, NULL, &opts));
    CHECK(test, !fout_options_read(12, argv, NULL));
}

static void opt_bad_flags(ctest_t *test) {
    char *argv[12];
    fout_options_t opts;
    opt_fill_base(argv);
    argv[1] = "--hosts";
    CHECK(test, !fout_options_read(12, argv, &opts));
    opt_fill_base(argv);
    argv[3] = "--log";
    CHECK(test, !fout_options_read(12, argv, &opts));
    opt_fill_base(argv);
    argv[5] = "--proxy";
    CHECK(test, !fout_options_read(12, argv, &opts));
    opt_fill_base(argv);
    argv[7] = "--other";
    CHECK(test, !fout_options_read(12, argv, &opts));
    opt_fill_base(argv);
    argv[9] = "oops";
    CHECK(test, !fout_options_read(12, argv, &opts));
}

static void opt_wrong_order(ctest_t *test) {
    char *argv[12];
    fout_options_t opts;
    opt_fill_base(argv);
    argv[1] = "--hosts";
    argv[3] = "--socket";
    CHECK(test, !fout_options_read(12, argv, &opts));
    opt_fill_base(argv);
    argv[5] = "--proxy";
    argv[7] = "--log";
    CHECK(test, !fout_options_read(12, argv, &opts));
}

static void opt_relative_paths(ctest_t *test) {
    static const int32_t places[5] = {2, 4, 6, 8, 10};
    char *argv[12];
    fout_options_t opts;
    for (size_t idx = 0; idx < 5u; idx++) {
        opt_fill_base(argv);
        argv[places[idx]] = "relative/path";
        CHECK(test, !fout_options_read(12, argv, &opts));
        opt_fill_base(argv);
        argv[places[idx]] = "";
        CHECK(test, !fout_options_read(12, argv, &opts));
        opt_fill_base(argv);
        argv[places[idx]] = NULL;
        CHECK(test, !fout_options_read(12, argv, &opts));
    }
}

static void opt_socket_lengths(ctest_t *test) {
    static char exact[108];
    static char longer[109];
    char *argv[12];
    fout_options_t opts;
    memset(exact, 'a', 107u);
    exact[0] = '/';
    exact[107] = '\0';
    memset(longer, 'b', 108u);
    longer[0] = '/';
    longer[108] = '\0';
    opt_fill_base(argv);
    argv[2] = exact;
    CHECK(test, fout_options_read(12, argv, &opts));
    argv[2] = longer;
    CHECK(test, !fout_options_read(12, argv, &opts));
}

static void opt_word_limits(ctest_t *test) {
    static char *words[270];
    fout_options_t opts;
    opt_fill_base(words);
    for (size_t idx = 11u; idx < 267u; idx++) {
        words[idx] = "arg";
    }
    CHECK(test, fout_options_read(266, words, &opts));
    CHECK_EQ_I64(test, opts.program_argc, 256);
    CHECK(test, !fout_options_read(267, words, &opts));
}

CTEST_SUITE("out_options",
    {"valid", opt_valid},
    {"missing_counts", opt_missing_counts},
    {"bad_flags", opt_bad_flags},
    {"wrong_order", opt_wrong_order},
    {"relative_paths", opt_relative_paths},
    {"socket_lengths", opt_socket_lengths},
    {"word_limits", opt_word_limits})
