#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootkeys/rootkeys.h"

enum { LONG_DIR_BYTES = 4097, LONG_HOST_BYTES = 254, LONG_AUDIENCE_BYTES = 129 };

static char long_text[LONG_DIR_BYTES + 1];

static core_str_t text_of(const char *text) {
    return text == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(text);
}

static root_keys_lines good_lines(void) {
    return (root_keys_lines){.dir = text_of("/srv/keys"),
                             .port = text_of("18100"),
                             .origin = text_of("https://keys.example.org"),
                             .audience = text_of("page-audience")};
}

static root_keys_around usual(void) {
    return (root_keys_around){.data_dir = "/srv/data",
                              .issuer = text_of("https://issuer.example"),
                              .audience = text_of("connector-audience"),
                              .ports = {8080, 18090, 18095, 18101}};
}

static bool says(const root_keys_lines *lines, const char *text) {
    root_keys_around around = usual();
    root_keys_verdict verdict = root_keys_judge(lines, &around);
    if (text == NULL) return verdict.problem == NULL;
    return verdict.problem != NULL && strstr(verdict.problem, text) != NULL;
}

static bool apart(const char *dir, const char *data_dir) {
    return root_keys_dir_apart(text_of(dir), text_of(data_dir));
}

static void t_four_good_lines_pass(ctest_t *test) {
    root_keys_lines lines = good_lines();
    root_keys_around around = usual();
    root_keys_verdict verdict = root_keys_judge(&lines, &around);
    CHECK(test, verdict.problem == NULL);
    CHECK(test, verdict.dir_usable);
    CHECK_EQ_U64(test, verdict.port, 18100);
}

static void t_the_first_missing_line_is_named(ctest_t *test) {
    root_keys_lines lines = good_lines();
    lines.audience = text_of(NULL);
    CHECK(test, says(&lines, "lacks KEYS_AUDIENCE"));
    lines.origin = text_of(NULL);
    CHECK(test, says(&lines, "lacks KEYS_ORIGIN"));
    lines.port = text_of(NULL);
    CHECK(test, says(&lines, "lacks KEYS_PORT"));
    lines.dir = text_of(NULL);
    CHECK(test, says(&lines, "lacks KEYS_DIR"));
}

static void t_the_directory_is_apart_from_the_data(ctest_t *test) {
    CHECK(test, apart("/srv/keys", "/srv/data"));
    CHECK(test, apart("/srv/data-keys", "/srv/data"));
    CHECK(test, apart("/srv/data", "/srv/data/deeper"));
    CHECK(test, !apart("/srv/data", "/srv/data"));
    CHECK(test, !apart("/srv/data/", "/srv/data"));
    CHECK(test, !apart("/srv/data", "/srv/data/"));
    CHECK(test, !apart("//srv///data/keys", "/srv/data"));
    CHECK(test, !apart("/srv/data/keys", "//srv//data//"));
    CHECK(test, !apart("/srv/keys", "/"));
}

static void t_a_directory_that_cannot_be_compared_is_refused(ctest_t *test) {
    CHECK(test, !apart("srv/keys", "/srv/data"));
    CHECK(test, !apart("", "/srv/data"));
    CHECK(test, !apart(NULL, "/srv/data"));
    CHECK(test, !apart("/srv/other/../data/keys", "/srv/data"));
    CHECK(test, !apart("/srv/./data", "/srv/data"));
    CHECK(test, !apart("/srv/keys", "data"));
    CHECK(test, !apart("/srv/keys", "/srv/x/../keys"));
    CHECK(test, !apart("/srv/ke\nys", "/srv/data"));
    CHECK(test, apart("/srv/..keys", "/srv/data"));
}

static void t_a_directory_name_has_4096_bytes_at_most(ctest_t *test) {
    memset(long_text, 'k', LONG_DIR_BYTES);
    long_text[0] = '/';
    long_text[LONG_DIR_BYTES] = '\0';
    CHECK(test, !apart(long_text, "/srv/data"));
    long_text[4096] = '\0';
    CHECK(test, apart(long_text, "/srv/data"));
}

static void t_a_bad_directory_is_named(ctest_t *test) {
    root_keys_lines lines = good_lines();
    lines.dir = text_of("/srv/data/keys");
    CHECK(test, says(&lines, "KEYS_DIR must be"));
    CHECK(test, !says(&lines, "/srv"));
}

static void t_a_port_is_a_plain_number(ctest_t *test) {
    static const char *const bad[] = {"", "0", "00001", "65536", "99999", "123456", "+80", "80 ", "0x50", "-1"};
    root_keys_lines lines = good_lines();
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        lines.port = text_of(bad[index]);
        CHECK(test, says(&lines, "KEYS_PORT must be"));
    }
    lines.port = text_of("65535");
    CHECK(test, says(&lines, NULL));
    lines.port = text_of("1");
    CHECK(test, says(&lines, NULL));
}

static void t_a_port_of_another_page_is_refused(ctest_t *test) {
    static const char *const taken[] = {"8080", "18090", "18095", "18101"};
    root_keys_lines lines = good_lines();
    for (uint32_t index = 0; index < sizeof taken / sizeof taken[0]; index++) {
        lines.port = text_of(taken[index]);
        CHECK(test, says(&lines, "KEYS_PORT must be"));
    }
}

static void t_an_origin_is_https_and_a_host(ctest_t *test) {
    static const char *const bad[] = {"", "https://", "http://keys.example.org", "https://keys.example.org/", "https://a b", "keys.example.org"};
    root_keys_lines lines = good_lines();
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        lines.origin = text_of(bad[index]);
        CHECK(test, says(&lines, "KEYS_ORIGIN must be"));
    }
    memset(long_text, 'h', LONG_HOST_BYTES);
    memcpy(long_text, "https://", 8);
    long_text[252] = '\0';
    lines.origin = text_of(long_text);
    CHECK(test, says(&lines, "KEYS_ORIGIN must be"));
    long_text[251] = '\0';
    lines.origin = text_of(long_text);
    CHECK(test, says(&lines, NULL));
}

static void t_an_audience_is_the_pages_own(ctest_t *test) {
    root_keys_lines lines = good_lines();
    lines.audience = text_of("connector-audience");
    CHECK(test, says(&lines, "KEYS_AUDIENCE must differ from ACCESS_AUDIENCE"));
    lines.audience = text_of("");
    CHECK(test, says(&lines, "KEYS_AUDIENCE must be 1 to 128"));
    memset(long_text, 'a', LONG_AUDIENCE_BYTES);
    long_text[LONG_AUDIENCE_BYTES] = '\0';
    lines.audience = text_of(long_text);
    CHECK(test, says(&lines, "KEYS_AUDIENCE must be 1 to 128"));
    long_text[128] = '\0';
    lines.audience = text_of(long_text);
    CHECK(test, says(&lines, NULL));
}

static void t_a_sign_in_without_an_issuer_has_no_page(ctest_t *test) {
    root_keys_lines lines = good_lines();
    root_keys_around around = usual();
    root_keys_verdict verdict;
    around.issuer = text_of("");
    verdict = root_keys_judge(&lines, &around);
    CHECK(test, verdict.problem != NULL && strstr(verdict.problem, "ACCESS_ISSUER") != NULL);
}

static void t_a_good_directory_stays_usable_beside_a_bad_line(ctest_t *test) {
    root_keys_lines lines = good_lines();
    root_keys_around around = usual();
    lines.port = text_of("no");
    CHECK(test, root_keys_judge(&lines, &around).dir_usable);
    lines.port = text_of(NULL);
    CHECK(test, root_keys_judge(&lines, &around).dir_usable);
    lines.dir = text_of("/srv/data");
    CHECK(test, !root_keys_judge(&lines, &around).dir_usable);
    around.data_dir = NULL;
    lines.dir = text_of("/srv/keys");
    CHECK(test, !root_keys_judge(&lines, &around).dir_usable);
}

CTEST_SUITE("rootkeys_lines",
            {"four_good_lines_pass", t_four_good_lines_pass},
            {"the_first_missing_line_is_named", t_the_first_missing_line_is_named},
            {"the_directory_is_apart_from_the_data", t_the_directory_is_apart_from_the_data},
            {"a_directory_that_cannot_be_compared_is_refused", t_a_directory_that_cannot_be_compared_is_refused},
            {"a_directory_name_has_4096_bytes_at_most", t_a_directory_name_has_4096_bytes_at_most},
            {"a_bad_directory_is_named", t_a_bad_directory_is_named},
            {"a_port_is_a_plain_number", t_a_port_is_a_plain_number},
            {"a_port_of_another_page_is_refused", t_a_port_of_another_page_is_refused},
            {"an_origin_is_https_and_a_host", t_an_origin_is_https_and_a_host},
            {"an_audience_is_the_pages_own", t_an_audience_is_the_pages_own},
            {"a_sign_in_without_an_issuer_has_no_page", t_a_sign_in_without_an_issuer_has_no_page},
            {"a_good_directory_stays_usable_beside_a_bad_line", t_a_good_directory_stays_usable_beside_a_bad_line})
