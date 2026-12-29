#include "apps/club/clubd/plan/clubd_page_store.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_need.h"
#include "ctest/ctest.h"

static clubd_store_room page_store_room;
static blockpage_link page_store_links[CLUBD_STORE_LINKS];

static void t_page_store_addresses(ctest_t *test) {
    size_t count = clubd_page_store_links(core_str_from_cstr("https://keys.example.test"), &page_store_room, page_store_links);
    CHECK_EQ_U64(test, count, CLUBD_STORE_LINKS);
    CHECK(test, core_str_eq(page_store_links[0].name, core_str_from_cstr("unlock")));
    CHECK(test, core_str_eq(page_store_links[0].address, core_str_from_cstr("https://keys.example.test/ui/vault/unseal")));
    CHECK(test, core_str_eq(page_store_links[2].name, core_str_from_cstr("key_2")));
    CHECK(test, core_str_eq(page_store_links[2].address,
                            core_str_from_cstr("https://keys.example.test/ui/vault/secrets/posting/edit/telegram-bot-token")));
}

static void t_page_store_too_long_gives_no_link(ctest_t *test) {
    char base[SCREENFRAME_LINK_BYTES];
    memset(base, 'a', sizeof base);
    core_str_t long_base = {base, sizeof base - 8};
    CHECK_EQ_U64(test, clubd_page_store_links(long_base, &page_store_room, page_store_links), 0);
}

static void t_page_store_is_for_owners_only(ctest_t *test) {
    root_page_link store = {.name = core_str_from_cstr("store"), .address = core_str_from_cstr("https://keys.example.test")};
    CHECK(test, clubd_page_link_met(&store, true));
    CHECK(test, !clubd_page_link_met(&store, false));
    store.need = clubd_page_need_of(core_str_from_cstr("everyone"));
    CHECK(test, !clubd_page_link_met(&store, false));
}

CTEST_SUITE("page_store",
            {"addresses", t_page_store_addresses},
            {"too_long_gives_no_link", t_page_store_too_long_gives_no_link},
            {"for_owners_only", t_page_store_is_for_owners_only})
