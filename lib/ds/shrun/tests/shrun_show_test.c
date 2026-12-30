#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shrun/shrun.h"

enum {
    SHRUN_SHOW_SOURCE = 120000
};

static char g_source[SHRUN_SHOW_SOURCE];
static char g_shown[SHRUN_SHOWN + 1];

static void show_of(core_str_t output, core_str_t errors, shrun_text *into) {
    shrun_said said = {.output = output, .errors = errors};
    *into = (shrun_text){g_shown, SHRUN_SHOWN, 0};
    shrun_show(&said, into);
    g_shown[into->length] = 0;
}

static void t_what_fits_is_whole(ctest_t *test) {
    shrun_text into = {0};
    memset(g_source, 'x', SHRUN_SHOWN);
    show_of((core_str_t){g_source, SHRUN_SHOWN}, (core_str_t){0}, &into);
    CHECK_EQ_U64(test, into.length, SHRUN_SHOWN);
    CHECK(test, memcmp(g_shown, g_source, SHRUN_SHOWN) == 0);
    show_of(core_str_from_cstr("a\n"), core_str_from_cstr("b\n"), &into);
    CHECK_EQ_STR(test, g_shown, "a\nb\n");
}

static void check_lines_case(ctest_t *test) {
    shrun_text into = {0};
    size_t len = 0;
    for (size_t index = 0; index < 10000u; index++) {
        int wrote = snprintf(g_source + len, 16, "line %05zu\n", index);
        if (wrote > 0) len += (size_t)wrote;
    }
    show_of((core_str_t){g_source, len}, (core_str_t){0}, &into);
    CHECK_EQ_U64(test, into.length, 64117u);
    CHECK(test, strstr(g_shown,
                       "[46002 bytes and 4182 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32000 | head -c 46002]\n") != NULL);
    show_of((core_str_t){g_source, len}, core_str_from_cstr("oops\n"), &into);
    CHECK_EQ_U64(test, into.length, 64070u);
    CHECK(test, strstr(g_shown, "[46013 bytes and 4183 lines left out here; to see more, ask for less at once]\n") != NULL);
}

static void check_utf8_case(ctest_t *test) {
    shrun_text into = {0};
    size_t len = 0;
    g_source[len++] = 'x';
    for (size_t index = 0; index < 40000u; index++) {
        g_source[len++] = (char)0xD0;
        g_source[len++] = (char)0xB6;
    }
    g_source[len++] = 'x';
    show_of((core_str_t){g_source, len}, (core_str_t){0}, &into);
    CHECK_EQ_U64(test, into.length, 64115u);
    CHECK(test, strstr(g_shown,
                       "\n[16004 bytes and 0 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32000 | head -c 16004]\n") != NULL);
    CHECK(test, g_shown[0] == 'x');
    CHECK(test, (uint8_t)g_shown[31997] == 0xD0 && (uint8_t)g_shown[31998] == 0xB6);
    CHECK(test, (uint8_t)g_shown[32116] == 0xD0 && (uint8_t)g_shown[32117] == 0xB6);
    CHECK(test, g_shown[64114] == 'x');
}

static void t_the_middle_is_named(ctest_t *test) {
    shrun_text into = {0};
    check_lines_case(test);
    memset(g_source, 'x', 70000u);
    show_of((core_str_t){g_source, 70000u}, (core_str_t){0}, &into);
    CHECK_EQ_U64(test, into.length, 64115u);
    CHECK(test, strstr(g_shown, "[6000 bytes and 0 lines left out here; to see them, put the line in ( ) and add: | tail -c +32001 | head -c 6000]\n") != NULL);
    check_utf8_case(test);
}

static void t_far_breaks_keep_both_sides(ctest_t *test) {
    shrun_text into = {0};
    memset(g_source, 'x', 100000u);
    g_source[100000u] = '\n';
    show_of((core_str_t){g_source, 100001u}, (core_str_t){0}, &into);
    CHECK(test, strstr(g_shown,
                       "\n[36001 bytes and 0 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32001 | head -c 36001]\n") != NULL);
    CHECK_EQ_U64(test, into.length, 64117u);
    CHECK(test, g_shown[into.length - 1u] == '\n' && g_shown[into.length - 2u] == 'x');
    g_source[0] = 'a';
    g_source[1] = '\n';
    memset(g_source + 2u, 'x', 100000u);
    show_of((core_str_t){g_source, 100002u}, (core_str_t){0}, &into);
    CHECK(test, strstr(g_shown,
                       "\n[36002 bytes and 0 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32001 | head -c 36002]\n") != NULL);
    CHECK_EQ_U64(test, into.length, 64117u);
    CHECK(test, g_shown[0] == 'a' && g_shown[1] == '\n' && g_shown[2] == 'x');
}

static void t_break_edge_at_near_limit(ctest_t *test) {
    shrun_text into = {0};
    memset(g_source, 'x', 100000u);
    g_source[SHRUN_SIDE - 4096u - 1u] = '\n';
    show_of((core_str_t){g_source, 100000u}, (core_str_t){0}, &into);
    CHECK(test, strstr(g_shown,
                       "\n[40096 bytes and 0 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +27905 | head -c 40096]\n") != NULL);
    memset(g_source, 'x', 100000u);
    g_source[SHRUN_SIDE - 4096u - 2u] = '\n';
    show_of((core_str_t){g_source, 100000u}, (core_str_t){0}, &into);
    CHECK(test, strstr(g_shown,
                       "\n[36000 bytes and 0 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32001 | head -c 36000]\n") != NULL);
    memset(g_source, 'x', 100000u);
    g_source[100000u - SHRUN_SIDE + 4096u - 1u] = '\n';
    show_of((core_str_t){g_source, 100000u}, (core_str_t){0}, &into);
    CHECK(test, strstr(g_shown,
                       "\n[40096 bytes and 1 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32001 | head -c 40096]\n") != NULL);
    memset(g_source, 'x', 100000u);
    g_source[100000u - SHRUN_SIDE + 4096u] = '\n';
    show_of((core_str_t){g_source, 100000u}, (core_str_t){0}, &into);
    CHECK(test, strstr(g_shown,
                       "\n[36000 bytes and 0 lines left out here; "
                       "to see them, put the line in ( ) and add: | tail -c +32001 | head -c 36000]\n") != NULL);
}

static size_t fill_utf8_far(const uint8_t *glyph, size_t width, size_t pad) {
    size_t len = 0;
    g_source[len++] = 'a';
    g_source[len++] = '\n';
    for (size_t index = 0; index < pad; index++) g_source[len++] = 'z';
    while (len + width + 2u <= 100000u) {
        memcpy(g_source + len, glyph, width);
        len += width;
    }
    g_source[len++] = '\n';
    g_source[len++] = 'b';
    return len;
}

static void check_utf8_edge(ctest_t *test, const char *mark, const uint8_t *glyph, size_t width) {
    const char *after = strchr(mark + 1, '\n');
    size_t pos = (size_t)(mark - g_shown);
    CHECK(test, pos >= width);
    if (pos >= width) {
        CHECK(test, ((uint8_t)g_shown[pos - width] & 0xC0u) != 0x80u);
        CHECK(test, memcmp(g_shown + pos - width, glyph, width) == 0);
    }
    CHECK(test, after != NULL);
    if (after == NULL) return;
    CHECK(test, ((uint8_t)after[1] & 0xC0u) != 0x80u);
    CHECK(test, memcmp(after + 1, glyph, width) == 0);
}

static void check_utf8_far_case(ctest_t *test, const uint8_t *glyph, size_t width, size_t pad) {
    shrun_text into = {0};
    size_t len = fill_utf8_far(glyph, width, pad);
    const char *mark = NULL;
    show_of((core_str_t){g_source, len}, (core_str_t){0}, &into);
    mark = strstr(g_shown, "\n[");
    CHECK(test, mark != NULL);
    if (mark != NULL) check_utf8_edge(test, mark, glyph, width);
    CHECK(test, g_shown[0] == 'a' && g_shown[into.length - 1u] == 'b');
}

static void t_utf8_cuts_without_near_break(ctest_t *test) {
    static const uint8_t two_byte[2] = {0xC3, 0xA9};
    static const uint8_t three_byte[3] = {0xE2, 0x82, 0xAC};
    static const uint8_t four_byte[4] = {0xF0, 0x9F, 0x98, 0x80};
    check_utf8_far_case(test, two_byte, 2, 1);
    check_utf8_far_case(test, three_byte, 3, 2);
    check_utf8_far_case(test, four_byte, 4, 3);
}

CTEST_SUITE("shrun_show",
            {"what_fits_is_whole", t_what_fits_is_whole},
            {"the_middle_is_named", t_the_middle_is_named},
            {"far_breaks_keep_both_sides", t_far_breaks_keep_both_sides},
            {"break_edge_at_near_limit", t_break_edge_at_near_limit},
            {"utf8_cuts_without_near_break", t_utf8_cuts_without_near_break})
