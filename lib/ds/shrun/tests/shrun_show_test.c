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

CTEST_SUITE("shrun_show",
            {"what_fits_is_whole", t_what_fits_is_whole},
            {"the_middle_is_named", t_the_middle_is_named})
