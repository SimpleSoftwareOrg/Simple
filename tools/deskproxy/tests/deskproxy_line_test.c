#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/deskproxy.h"

static char line_seen[DESKPROXY_LINE_BYTES + 1];

static const char *line_of(const char *host, deskproxy_verdict verdict, int64_t utc) {
    const deskproxy_record record = {core_str_from_cstr(host), 443u, verdict};
    size_t length = deskproxy_line_write(&record, utc, line_seen, DESKPROXY_LINE_BYTES);
    line_seen[length] = '\0';
    return line_seen;
}

static void line_allowed(ctest_t *test) {
    CHECK_EQ_STR(test, line_of("shop.example", DESKPROXY_ALLOWED, 1766458618), "2025-12-23T02:56:58Z shop.example 443 allowed\n");
}

static void line_reasons(ctest_t *test) {
    static const char *const words[] = {
        "allowed", "refused no-request", "refused slow-head", "refused long-head", "refused bad-request",
        "refused bad-name", "refused bad-hosts-file", "refused not-listed", "refused plain-http", "refused port",
        "refused no-address", "refused closed-address", "refused no-answer",
    };
    CHECK_EQ_U64(test, sizeof words / sizeof words[0], (size_t)DESKPROXY_NO_ANSWER + 1u);
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        const char *line = line_of("shop.example", (deskproxy_verdict)index, 0);
        CHECK(test, strncmp(line, "1970-01-01T00:00:00Z shop.example 443 ", 38u) == 0);
        CHECK(test, strncmp(line + 38, words[index], strlen(words[index])) == 0);
        CHECK_EQ_STR(test, line + 38 + strlen(words[index]), "\n");
    }
}

static void line_strange_name(ctest_t *test) {
    static const char want[] = "1970-01-01T00:00:00Z bad-name 443 refused bad-name\n";
    CHECK_EQ_STR(test, line_of("Shop.example", DESKPROXY_BAD_NAME, 0), want);
    CHECK_EQ_STR(test, line_of("a.example\n2025 b.example 443 allowed", DESKPROXY_BAD_NAME, 0), want);
    CHECK_EQ_STR(test, line_of("user:secret@a.example", DESKPROXY_BAD_NAME, 0), want);
    CHECK_EQ_STR(test, line_of("\033[2Ja.example", DESKPROXY_BAD_NAME, 0), want);
}

static void line_without_host(ctest_t *test) {
    CHECK_EQ_STR(test, line_of("", DESKPROXY_SLOW_HEAD, 0), "1970-01-01T00:00:00Z - - refused slow-head\n");
}

static void line_time_range(ctest_t *test) {
    CHECK_EQ_STR(test, line_of("", DESKPROXY_NO_REQUEST, -1), "1970-01-01T00:00:00Z - - refused no-request\n");
    CHECK_EQ_STR(test, line_of("", DESKPROXY_NO_REQUEST, 7258118399), "2199-12-31T23:59:59Z - - refused no-request\n");
    CHECK_EQ_STR(test, line_of("", DESKPROXY_NO_REQUEST, 7258118400), "1970-01-01T00:00:00Z - - refused no-request\n");
}

static void line_longest_name(ctest_t *test) {
    char name[129];
    for (size_t index = 0; index < 128u; index++) {
        name[index] = index % 32u == 31u ? '.' : 'a';
    }
    name[127] = 'b';
    name[128] = '\0';
    CHECK_EQ_U64(test, strlen(line_of(name, DESKPROXY_BAD_HOSTS, 0)), 21u + 128u + 5u + 22u + 1u);
}

static void line_refuses_misuse(ctest_t *test) {
    const deskproxy_record record = {core_str_from_cstr("a.example"), 443u, DESKPROXY_ALLOWED};
    const deskproxy_record strange = {core_str_from_cstr("a.example"), 443u, (deskproxy_verdict)13};
    CHECK_EQ_U64(test, deskproxy_line_write(&record, 0, line_seen, 20u), 0u);
    CHECK_EQ_U64(test, deskproxy_line_write(&strange, 0, line_seen, sizeof line_seen), 0u);
}

CTEST_SUITE("deskproxy_line", {"allowed", line_allowed}, {"reasons", line_reasons}, {"strange_name", line_strange_name},
            {"without_host", line_without_host}, {"time_range", line_time_range}, {"longest_name", line_longest_name},
            {"refuses_misuse", line_refuses_misuse})
