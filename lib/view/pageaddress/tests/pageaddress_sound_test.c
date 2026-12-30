#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageaddress/tests/kit.h"

enum { KINDS = 12, SAMPLES = 13, MANY = 129 };

static const char *const kinds[KINDS] = {"{night}", "{month}", "{number}", "{id}", "{name}", "{own}", "{till}", "{eik}", "{place}",
                                         "{form}", "{field}", "{line}"};
static const char *const samples[SAMPLES] = {"2026-12-26", "2026-12", "7", "0", "0f8a1b2c-3d4e-4f60-8a9b-0123456789ab", "abc", "_a",
                                             "new-1", "123456789", "0123456789abcdef0123456789abcdef", "abc.1", "a__b", "105.17"};

static pageaddress_row address_plain(const char *name, const char *pattern) {
    return (pageaddress_row){name, pattern, NULL, "t", "h", 0, 0, {0}, NULL};
}

static pageaddress_fault fault_of(const char *first, const char *second) {
    static pageaddress_row rows[2];
    uint16_t bad = 0;
    rows[0] = address_plain("first", first);
    rows[1] = address_plain("second", second);
    return pageaddress_sound(rows, 2, &bad);
}

static pageaddress_fault address_alone(const char *pattern) {
    static pageaddress_row row;
    uint16_t bad = 0;
    row = address_plain("only", pattern);
    return pageaddress_sound(&row, 1, &bad);
}

static bool value_fits(const char *kind, const char *value) {
    static char shape[32];
    static char text[96];
    static pageaddress_row row;
    pageaddress address;
    int shaped = snprintf(shape, sizeof shape, "/v/%s", kind);
    int written = snprintf(text, sizeof text, "/v/%s", value);
    row = address_plain("v", shape);
    return shaped > 0 && written > 0 && pageaddress_read(&row, 1, core_str_from_cstr(text), &address);
}

static bool kinds_share_a_text(const char *first, const char *second) {
    for (size_t index = 0; index < SAMPLES; index++) {
        if (value_fits(first, samples[index]) && value_fits(second, samples[index])) return true;
    }
    return false;
}

static pageaddress_fault fault_of_kinds(const char *first, const char *second) {
    static char one[32];
    static char other[32];
    int left = snprintf(one, sizeof one, "/v/%s", first);
    int right = snprintf(other, sizeof other, "/v/%s", second);
    return left > 0 && right > 0 ? fault_of(one, other) : PAGEADDRESS_BAD_ROW;
}

static void t_two_placeholders_that_share_a_text_are_ambiguous(ctest_t *test) {
    for (size_t first = 0; first < KINDS; first++) {
        for (size_t second = 0; second < KINDS; second++) {
            bool shared = kinds_share_a_text(kinds[first], kinds[second]);
            CHECK_EQ_I64(test, fault_of_kinds(kinds[first], kinds[second]), shared ? PAGEADDRESS_AMBIGUOUS : PAGEADDRESS_SOUND);
        }
    }
}

static void t_the_same_pattern_twice_is_ambiguous(ctest_t *test) {
    CHECK_EQ_I64(test, fault_of("/a/b", "/a/b"), PAGEADDRESS_AMBIGUOUS);
    CHECK_EQ_I64(test, fault_of("/a/{number}", "/a/{number}"), PAGEADDRESS_AMBIGUOUS);
    CHECK_EQ_I64(test, fault_of("/", "/"), PAGEADDRESS_AMBIGUOUS);
}

static void t_crossed_fixed_words_are_ambiguous(ctest_t *test) {
    CHECK_EQ_I64(test, fault_of("/a/x/{name}", "/a/{name}/y"), PAGEADDRESS_AMBIGUOUS);
    CHECK_EQ_I64(test, fault_of("/a/x/{name}", "/a/{name}/{number}"), PAGEADDRESS_SOUND);
    CHECK_EQ_I64(test, fault_of("/a/x", "/a/{number}"), PAGEADDRESS_SOUND);
    CHECK_EQ_I64(test, fault_of("/a/store", "/a/{till}"), PAGEADDRESS_SOUND);
}

static void t_a_reserved_path_stops_the_table(ctest_t *test) {
    static const char *const reserved[] = {"/ui/x", "/cdn-cgi/x", "/app/x", "/pic/x", "/look", "/press", "/text", "/receipt",
                                           "/pic-ok", "/{name}", "/{number}/a"};
    static const char *const allowed[] = {"/pick/x", "/looks", "/ui", "/look/x", "/app", "/a/ui"};
    for (size_t index = 0; index < sizeof reserved / sizeof reserved[0]; index++) CHECK_EQ_I64(test, address_alone(reserved[index]), PAGEADDRESS_RESERVED);
    for (size_t index = 0; index < sizeof allowed / sizeof allowed[0]; index++) CHECK_EQ_I64(test, address_alone(allowed[index]), PAGEADDRESS_SOUND);
}

static void t_a_pattern_of_another_form_is_refused(ctest_t *test) {
    static const char *const bad[] = {"", "a", "/a/", "//a", "/A", "/{nope}", "/a/{name", "/a b", "/a?x", "/a.b",
                                      "/a/{name}/{name}/{name}"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK_EQ_I64(test, address_alone(bad[index]), PAGEADDRESS_BAD_PATTERN);
    CHECK_EQ_I64(test, address_alone("/a/{name}/{name}"), PAGEADDRESS_SOUND);
}

static void t_every_parent_exists(ctest_t *test) {
    static pageaddress_row rows[2];
    uint16_t bad = 0;
    rows[0] = (pageaddress_row){"top", "/a", NULL, "t", "h", 0, 0, {0}, NULL};
    rows[1] = (pageaddress_row){"under", "/a/b", "top", "t", "h", 0, 0, {0}, NULL};
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_SOUND);
    rows[1].parent = "other";
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_NO_PARENT);
    CHECK_EQ_U64(test, bad, 1);
    rows[1].parent = "under";
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_CIRCLE);
}

static void t_rows_that_are_each_others_parent_are_a_circle(ctest_t *test) {
    static pageaddress_row rows[3];
    uint16_t bad = 0;
    rows[0] = (pageaddress_row){"one", "/a", "two", "t", "h", 0, 0, {0}, NULL};
    rows[1] = (pageaddress_row){"two", "/b", "one", "t", "h", 0, 0, {0}, NULL};
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_CIRCLE);
    rows[1].parent = "three";
    rows[2] = (pageaddress_row){"three", "/c", "one", "t", "h", 0, 0, {0}, NULL};
    CHECK_EQ_I64(test, pageaddress_sound(rows, 3, &bad), PAGEADDRESS_CIRCLE);
    rows[2].parent = NULL;
    CHECK_EQ_I64(test, pageaddress_sound(rows, 3, &bad), PAGEADDRESS_SOUND);
    CHECK_EQ_I64(test, PAGEADDRESS_CIRCLE, 7);
}

static void t_the_row_at_fault_is_named(ctest_t *test) {
    static pageaddress_row rows[3];
    uint16_t bad = 9;
    rows[0] = (pageaddress_row){"zero", "/a", "one", "t", "h", 0, 0, {0}, NULL};
    rows[1] = (pageaddress_row){"one", "/b", "gone", "t", "h", 0, 0, {0}, NULL};
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_NO_PARENT);
    CHECK_EQ_U64(test, bad, 1);
    rows[1].parent = "one";
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_CIRCLE);
    CHECK_EQ_U64(test, bad, 1);
    rows[1].parent = "two";
    rows[2] = (pageaddress_row){"two", "/c", "one", "t", "h", 0, 0, {0}, NULL};
    CHECK_EQ_I64(test, pageaddress_sound(rows, 3, &bad), PAGEADDRESS_CIRCLE);
    CHECK_EQ_U64(test, bad, 1);
}

static void t_a_row_needs_its_texts_and_known_names(ctest_t *test) {
    static pageaddress_row rows[2];
    uint16_t bad = 0;
    rows[0] = address_plain("same", "/a");
    rows[1] = address_plain("same", "/b");
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_BAD_ROW);
    rows[1] = address_plain("", "/b");
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_BAD_ROW);
    rows[1] = address_plain("next", "/b");
    rows[1].takes = 1;
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_BAD_ROW);
    rows[1].takes = 1 << 10;
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_BAD_ROW);
    rows[1].takes = 0;
    rows[1].title = NULL;
    CHECK_EQ_I64(test, pageaddress_sound(rows, 2, &bad), PAGEADDRESS_BAD_ROW);
}

static void t_the_longest_path_is_at_most_128_bytes(ctest_t *test) {
    static char pattern[160];
    memset(pattern, 'a', sizeof pattern);
    pattern[0] = '/';
    pattern[128] = '\0';
    CHECK_EQ_I64(test, address_alone(pattern), PAGEADDRESS_SOUND);
    pattern[128] = 'a';
    pattern[129] = '\0';
    CHECK_EQ_I64(test, address_alone(pattern), PAGEADDRESS_TOO_LONG);
    CHECK(test, snprintf(pattern + 117, 40, "/{number}") > 0);
    CHECK_EQ_I64(test, address_alone(pattern), PAGEADDRESS_SOUND);
    pattern[117] = 'a';
    CHECK(test, snprintf(pattern + 118, 40, "/{number}") > 0);
    CHECK_EQ_I64(test, address_alone(pattern), PAGEADDRESS_TOO_LONG);
}

static void t_a_table_has_1_to_128_rows(ctest_t *test) {
    static pageaddress_row rows[MANY];
    static char names[MANY][16];
    static char patterns[MANY][16];
    uint16_t bad = 0;
    for (uint16_t index = 0; index < MANY; index++) {
        CHECK(test, snprintf(names[index], 16, "n%u", index) > 0);
        CHECK(test, snprintf(patterns[index], 16, "/p%u", index) > 0);
        rows[index] = address_plain(names[index], patterns[index]);
    }
    CHECK_EQ_I64(test, pageaddress_sound(rows, 0, &bad), PAGEADDRESS_BAD_ROW);
    CHECK_EQ_I64(test, pageaddress_sound(rows, 128, &bad), PAGEADDRESS_SOUND);
    CHECK_EQ_I64(test, pageaddress_sound(rows, 129, &bad), PAGEADDRESS_BAD_ROW);
}

CTEST_SUITE("pageaddress_sound",
    { "two_placeholders_that_share_a_text_are_ambiguous", t_two_placeholders_that_share_a_text_are_ambiguous },
    { "the_same_pattern_twice_is_ambiguous", t_the_same_pattern_twice_is_ambiguous },
    { "crossed_fixed_words_are_ambiguous", t_crossed_fixed_words_are_ambiguous },
    { "a_reserved_path_stops_the_table", t_a_reserved_path_stops_the_table },
    { "a_pattern_of_another_form_is_refused", t_a_pattern_of_another_form_is_refused },
    { "every_parent_exists", t_every_parent_exists },
    { "the_row_at_fault_is_named", t_the_row_at_fault_is_named },
    { "rows_that_are_each_others_parent_are_a_circle", t_rows_that_are_each_others_parent_are_a_circle },
    { "a_row_needs_its_texts_and_known_names", t_a_row_needs_its_texts_and_known_names },
    { "the_longest_path_is_at_most_128_bytes", t_the_longest_path_is_at_most_128_bytes },
    { "a_table_has_1_to_128_rows", t_a_table_has_1_to_128_rows })
