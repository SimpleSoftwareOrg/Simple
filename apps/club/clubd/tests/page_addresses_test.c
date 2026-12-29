#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/club_script.h"
#include "apps/club/face/addresses.h"
#include "ctest/ctest.h"

enum { ADDRESSES_LINE_BYTES = 4096 };

static char addresses_line[ADDRESSES_LINE_BYTES];

typedef struct addresses_kind {
    const char *word;
    const char *expression;
} addresses_kind;

static const addresses_kind addresses_kinds[] = {{"{night}", "20\\d\\d-(?:0[1-9]|1[0-2])-(?:0[1-9]|[12]\\d|3[01])"},
                                                 {"{till}", "(?:new-)?\\d{1,10}"},
                                                 {"{line}", "[1-9]\\d{0,9}(?:\\.[1-9]\\d{0,9}){0,2}"},
                                                 {"{form}", "[0-9a-f]{32}"}};

static bool addresses_thing(core_buf_t *line, core_str_t word) {
    for (size_t index = 0; index < sizeof addresses_kinds / sizeof addresses_kinds[0]; index++) {
        if (!core_str_eq(word, core_str_from_cstr(addresses_kinds[index].word))) continue;
        core_buf_put_str(line, core_str_from_cstr(addresses_kinds[index].expression));
        return true;
    }
    return false;
}

static bool addresses_pattern(core_buf_t *line, const char *pattern) {
    core_str_t rest = core_str_from_cstr(pattern + 1);
    core_str_t word = {0};
    core_buf_put_str(line, core_str_from_cstr("\\/"));
    for (bool more = rest.len > 0; more;) {
        core_str_t after = {0};
        more = core_str_split_once(rest, core_str_from_cstr("/"), &word, &after);
        if (core_str_starts_with(word, core_str_from_cstr("{")) && !addresses_thing(line, word)) return false;
        if (!core_str_starts_with(word, core_str_from_cstr("{"))) core_buf_put_str(line, word);
        if (more) core_buf_put_str(line, core_str_from_cstr("\\/"));
        rest = after;
    }
    return true;
}

static bool addresses_under(core_buf_t *line, const char *above, const char *pattern) {
    size_t shared = strlen(above);
    if (shared < 2 || strncmp(pattern, above, shared) != 0) return false;
    if (strcmp(pattern + shared, "/{month}") == 0) {
        core_buf_put_str(line, core_str_from_cstr("(?:\\/20\\d\\d-(?:0[1-9]|1[0-2]))?"));
        return true;
    }
    if (strcmp(pattern + shared, "/money") != 0) return false;
    core_buf_put_str(line, core_str_from_cstr("(?:\\/(?:money|sold))?"));
    return true;
}

static const char *addresses_built(void) {
    core_buf_t line;
    if (!core_buf_init(&line, addresses_line, sizeof addresses_line)) return "";
    core_buf_put_str(&line, core_str_from_cstr("\nconst ADDRESS = /^(?:"));
    for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
        if (club_addresses[index].takes != 1 << PAGEADDRESS_AFTER) return "";
        if (strcmp(club_addresses[index].pattern, "/night/{night}/sold") == 0) continue;
        if (index > 0 && addresses_under(&line, club_addresses[index - 1].pattern, club_addresses[index].pattern)) continue;
        if (index > 0) core_buf_put_char(&line, '|');
        if (!addresses_pattern(&line, club_addresses[index].pattern)) return "";
    }
    core_buf_put_str(&line, core_str_from_cstr(")(?:\\?after=[a-z][a-z0-9_]{0,23}\\.[A-Za-z0-9._-]{1,64})?$/;\n"));
    return core_buf_cstr(&line);
}

static void page_addresses_the_table_is_sound(ctest_t *test) {
    uint16_t bad = 0;
    CHECK_EQ_U64(test, pageaddress_sound(club_addresses, CLUB_ADDRESSES, &bad), PAGEADDRESS_SOUND);
    CHECK_EQ_U64(test, bad, 0);
}

static void page_addresses_an_article_has_up_to_three_numbers(ctest_t *test) {
    static const char *const good[] = {"/knowhow/105", "/knowhow/105.41", "/knowhow/105.41.2", "/knowhow/4294967295.4294967295.4294967295"};
    static const char *const bad[] = {"/knowhow/105.0.2", "/knowhow/105.41.02", "/knowhow/105.41.", "/knowhow/105.41.2.3"};
    pageaddress address = {0};
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK(test, pageaddress_read(club_addresses, CLUB_ADDRESSES, core_str_from_cstr(good[index]), &address));
    }
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !pageaddress_read(club_addresses, CLUB_ADDRESSES, core_str_from_cstr(bad[index]), &address));
    }
}

static void page_addresses_a_thing_has_one_page(ctest_t *test) {
    for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
        for (uint32_t other = 0; other < index && club_addresses[index].thing[0] != '\0'; other++) {
            CHECK(test, strcmp(club_addresses[other].thing, club_addresses[index].thing) != 0);
        }
    }
}

static void page_addresses_the_script_knows_the_same_ones(ctest_t *test) {
    core_str_t script = {.ptr = (const char *)clubd_club_script, .len = clubd_club_script_len};
    core_str_t name = core_str_from_cstr("const ADDRESS = ");
    size_t place = core_str_find(script, name);
    CHECK(test, addresses_built()[0] == '\n');
    CHECK(test, core_str_find(script, core_str_from_cstr(addresses_built())) != CORE_NPOS);
    CHECK(test, place != CORE_NPOS);
    if (place == CORE_NPOS) return;
    core_str_t rest = {.ptr = script.ptr + place + 1, .len = script.len - place - 1};
    CHECK(test, core_str_find(rest, name) == CORE_NPOS);
}

CTEST_SUITE("page_addresses", {"the_table_is_sound", page_addresses_the_table_is_sound},
            {"an_article_has_up_to_three_numbers", page_addresses_an_article_has_up_to_three_numbers},
            {"a_thing_has_one_page", page_addresses_a_thing_has_one_page},
            {"the_script_knows_the_same_ones", page_addresses_the_script_knows_the_same_ones})
