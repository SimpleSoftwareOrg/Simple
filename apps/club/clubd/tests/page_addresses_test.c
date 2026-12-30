#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "ctest/ctest.h"

static void page_addresses_the_table_is_sound(ctest_t *test) {
    uint16_t bad = 0;
    CHECK(test, clubd_plan_fresh(NULL) && clubd_plan_rules.address_count >= 14);
    CHECK_EQ_U64(test, pageaddress_sound(clubd_plan_rules.addresses, clubd_plan_rules.address_count, &bad), PAGEADDRESS_SOUND);
    CHECK_EQ_U64(test, bad, 0);
}

static void page_addresses_an_article_has_up_to_three_numbers(ctest_t *test) {
    static const char *const good[] = {"/knowhow/105", "/knowhow/105.41", "/knowhow/105.41.2", "/knowhow/4294967295.4294967295.4294967295"};
    static const char *const bad[] = {"/knowhow/105.0.2", "/knowhow/105.41.02", "/knowhow/105.41.", "/knowhow/105.41.2.3"};
    pageaddress address = {0};
    CHECK(test, clubd_plan_fresh(NULL));
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK(test, pageaddress_read(clubd_plan_rules.addresses, clubd_plan_rules.address_count, core_str_from_cstr(good[index]), &address));
    }
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !pageaddress_read(clubd_plan_rules.addresses, clubd_plan_rules.address_count, core_str_from_cstr(bad[index]), &address));
    }
}

static void page_addresses_a_thing_has_one_page(ctest_t *test) {
    CHECK(test, clubd_plan_fresh(NULL));
    const pageaddress_row *rows = clubd_plan_rules.addresses;
    for (uint32_t index = 0; index < clubd_plan_rules.address_count; index++) {
        for (uint32_t other = 0; other < index && rows[index].thing[0] != '\0'; other++) {
            CHECK(test, strcmp(rows[other].thing, rows[index].thing) != 0);
        }
    }
}

static void page_addresses_the_script_takes_every_sound_one(ctest_t *test) {
    static const char expression[] = "\nconst ADDRESS = /^\\/(?!\\/)[a-z\\d._/-]*(?:\\?(?:after|try)=[\\w.,=-]+)?$/;\n";
    core_str_t script = {.ptr = (const char *)clubd_club_script, .len = clubd_club_script_len};
    core_str_t name = core_str_from_cstr("const ADDRESS = ");
    size_t place = core_str_find(script, name);
    CHECK(test, core_str_find(script, core_str_from_cstr(expression)) != CORE_NPOS);
    CHECK(test, place != CORE_NPOS);
    if (place == CORE_NPOS) return;
    core_str_t rest = {.ptr = script.ptr + place + 1, .len = script.len - place - 1};
    CHECK(test, core_str_find(rest, name) == CORE_NPOS);
}

CTEST_SUITE("page_addresses", {"the_table_is_sound", page_addresses_the_table_is_sound},
            {"an_article_has_up_to_three_numbers", page_addresses_an_article_has_up_to_three_numbers},
            {"a_thing_has_one_page", page_addresses_a_thing_has_one_page},
            {"the_script_takes_every_sound_one", page_addresses_the_script_takes_every_sound_one})
