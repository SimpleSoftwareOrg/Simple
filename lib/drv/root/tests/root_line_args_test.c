#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootsetup/rootsetup.h"

static root_args root_line_args_value;

static bool root_line_args_parses(const char *const *words, int count) {
    root_words given = {.count = count, .words = (char **)(uintptr_t)words};
    return root_args_parse(&given, &root_line_args_value);
}

static bool root_line_args_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&root_line_args_value;
    for (size_t index = 0; index < sizeof root_line_args_value; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void root_line_args_refused(ctest_t *test, const char *const *words, int count) {
    memset(&root_line_args_value, 0x5A, sizeof root_line_args_value);
    CHECK(test, !root_line_args_parses(words, count));
    CHECK(test, root_line_args_zero());
}

static void t_root_line_args_absent_keeps_zero(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "80"};
    CHECK(test, root_line_args_parses(words, 6));
    CHECK_EQ_U64(test, root_line_args_value.line_port, 0);
}

static void t_root_line_args_valid_port_parses(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "80",
                                        "--line-port", "18092"};
    CHECK(test, root_line_args_parses(words, 8));
    CHECK_EQ_U64(test, root_line_args_value.line_port, 18092);
}

static void t_root_line_args_out_of_range_refused(ctest_t *test) {
    static const char *const ports[] = {"0", "65536", "123456", "8o80", "-1", ""};
    const char *words[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "80", "--line-port", NULL};
    for (uint32_t index = 0; index < sizeof ports / sizeof ports[0]; index++) {
        words[7] = ports[index];
        root_line_args_refused(test, words, 8);
    }
}

static void t_root_line_args_equal_other_ports_refused(ctest_t *test) {
    static const char *const main[] = {"demo", "serve", "--dir", "/a", "--port", "80", "--line-port", "80"};
    static const char *const media[] = {"demo", "serve", "--dir", "/a", "--port", "80", "--media-port", "81",
                                        "--media-origin", "https://media.example", "--line-port", "81"};
    static const char *const hooks[] = {"demo", "serve", "--dir", "/a", "--port", "80", "--hooks-port", "82",
                                        "--line-port", "82"};
    root_line_args_refused(test, main, 8);
    root_line_args_refused(test, media, 12);
    root_line_args_refused(test, hooks, 10);
}

static void t_root_line_args_duplicate_refused(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/a", "--port", "80", "--line-port", "81",
                                        "--line-port", "82"};
    root_line_args_refused(test, words, 10);
}

static void t_root_line_args_all_four_distinct_parse(ctest_t *test) {
    static const char *const words[] = {"demo", "serve", "--dir", "/a", "--port", "80", "--media-port", "81",
                                        "--media-origin", "https://media.example", "--hooks-port", "82",
                                        "--line-port", "83"};
    CHECK(test, root_line_args_parses(words, 14));
    CHECK_EQ_U64(test, root_line_args_value.media_port, 81);
    CHECK_EQ_U64(test, root_line_args_value.hooks_port, 82);
    CHECK_EQ_U64(test, root_line_args_value.line_port, 83);
}

CTEST_SUITE("root_line_args",
            {"absent_keeps_zero", t_root_line_args_absent_keeps_zero},
            {"valid_port_parses", t_root_line_args_valid_port_parses},
            {"out_of_range_refused", t_root_line_args_out_of_range_refused},
            {"equal_other_ports_refused", t_root_line_args_equal_other_ports_refused},
            {"duplicate_refused", t_root_line_args_duplicate_refused},
            {"all_four_distinct_parse", t_root_line_args_all_four_distinct_parse})
