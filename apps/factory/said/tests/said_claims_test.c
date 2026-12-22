#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/scan/scan_report.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/said_page/said_page.h"

enum { REPORT_BYTES = 1024, PAGE_BYTES = 8000, PAGE_WIDTH = 200, PAGE_LINES = 100, SPLIT_AT = 62, SEEN = 15 };

typedef struct claim {
    size_t split;
    size_t first;
    size_t end;
} claim;

static const char fake[] = "fake-model-key-Aa1Bb2Cc3Dd4Ee5Ff6Aa1Bb2Cc3Dd4Ee5Ff6Aa1Bb2Cc3Dd4Ee5Ff6";
static const char harmless[] = "make-test-in-core-and-in-every-package-below-it-and-then-the-lint-and-all";

_Static_assert(sizeof harmless >= sizeof fake, "both words have the same places");

static char report_text[REPORT_BYTES];
static char page_text[PAGE_BYTES + 1];
static core_buf_t shown;
static scan_key key;
static scan_room scanner;
static said_page_room room;

static void put_words(core_buf_t *into, const char *words) {
    core_buf_put_str(into, core_str_from_cstr(words));
}

static void put_letter(core_buf_t *into, char letter, bool escaped) {
    static const char digits[] = "0123456789abcdef";
    unsigned char code = (unsigned char)letter;
    if (!escaped) {
        core_buf_put_char(into, letter);
        return;
    }
    put_words(into, "\\u00");
    core_buf_put_char(into, digits[code >> 4u]);
    core_buf_put_char(into, digits[code & 15u]);
}

static core_str_t report_with(const char *word, const claim *how) {
    core_buf_t into;
    (void)core_buf_init(&into, report_text, sizeof report_text);
    put_words(&into, "{\"schema\":1,\"checks\":[{\"command\":\"");
    for (size_t index = 0; index + 1u < sizeof fake; index++) {
        if (how->split != 0u && index == how->split) put_words(&into, "\",\"result\":\"passed\"},{\"command\":\"");
        put_letter(&into, word[index], index >= how->first && index < how->end);
    }
    put_words(&into, " rest\",\"result\":\"passed\"}],\"open_questions\":[]}");
    return core_buf_str(&into);
}

static uint8_t scanned(core_str_t text) {
    return scan_report(&key, &scanner, (const unsigned char *)text.ptr, text.len);
}

static bool page_shows(core_str_t text, const char *word) {
    static const page_ask ask = {.part = 0, .width = PAGE_WIDTH, .bytes = PAGE_BYTES, .rows = PAGE_LINES};
    const said_page_from from = {.report = text, .room = &room};
    char start[SEEN + 1] = {0};
    memcpy(start, word, SEEN);
    (void)core_buf_init(&shown, page_text, sizeof page_text);
    (void)said_page_write(&shown, &from, &ask);
    return strstr(core_buf_cstr(&shown), start) != NULL;
}

static void t_the_key_in_a_claimed_check_is_found_however_it_is_spelled(ctest_t *test) {
    static const claim claims[] = {{0, 0, 0}, {SPLIT_AT, 0, 0}, {0, 0, sizeof fake}, {0, 20, 21}, {SPLIT_AT, 0, sizeof fake}};
    CHECK(test, scan_key_take((const unsigned char *)fake, sizeof fake - 1u, &key));
    for (size_t index = 0; index < sizeof claims / sizeof claims[0]; index++) {
        CHECK(test, page_shows(report_with(fake, &claims[index]), fake));
        CHECK_EQ_U64(test, scanned(report_with(fake, &claims[index])), SCAN_FOUND);
        CHECK(test, page_shows(report_with(harmless, &claims[index]), harmless));
        CHECK_EQ_U64(test, scanned(report_with(harmless, &claims[index])), SCAN_CLEAN);
    }
}

CTEST_SUITE("said_claims", {"the_key_in_a_claimed_check_is_found_however_it_is_spelled", t_the_key_in_a_claimed_check_is_found_however_it_is_spelled})
