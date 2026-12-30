#include "apps/club/clubd/plan/clubd_page_store.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_need.h"
#include "ctest/ctest.h"

static clubd_store_room page_store_room;
static blockpage_link page_store_links[CLUBD_STORE_LINKS];

static keycard_ask page_store_ask(keycard_state state, keycard_held held, keycard_show show) {
    return (keycard_ask){.state = state, .held = {held, held, held},
                         .entries = {"TELEGRAM_BOT_TOKEN_TEST", "TELEGRAM_BOT_TOKEN", "TELEGRAM_STAFF_BOT_TOKEN"},
                         .used = {false, true, false}, .show = show, .linked = true};
}

static size_t page_store_made(keycard_ask ask) {
    memset(page_store_links, 0, sizeof page_store_links);
    return clubd_page_store_links(core_str_from_cstr("https://keys.example.test"), &ask, &page_store_room, page_store_links);
}

static bool page_store_is(size_t place, const char *name, const char *address) {
    return core_str_eq(page_store_links[place].name, core_str_from_cstr(name)) && core_str_eq(page_store_links[place].address, core_str_from_cstr(address));
}

static void t_page_store_addresses(ctest_t *test) {
    CHECK_EQ_U64(test, page_store_made(page_store_ask(KEYCARD_LOCKED, KEYCARD_HELD_NOT_KNOWN, KEYCARD_SHOW_WRONG)), 1);
    CHECK(test, page_store_is(0, "store", "https://keys.example.test/ui/vault/unseal"));
    CHECK_EQ_U64(test, page_store_made(page_store_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE, KEYCARD_SHOW_FINE)), 1);
    CHECK(test, page_store_is(0, "store", "https://keys.example.test/ui/vault/secrets/posting/list"));
    CHECK_EQ_U64(test, page_store_made(page_store_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING, KEYCARD_SHOW_NOW)), 1);
    CHECK(test, page_store_is(0, "store", "https://keys.example.test/ui/vault/secrets/posting/edit/telegram-bot-token"));
    CHECK_EQ_U64(test, page_store_made(page_store_ask(KEYCARD_AWAY, KEYCARD_HELD_NOT_KNOWN, KEYCARD_SHOW_WRONG)), 0);
}

static void t_page_store_only_a_wanting_key_has_a_link(ctest_t *test) {
    keycard_ask ask = page_store_ask(KEYCARD_OPEN, KEYCARD_HELD_THERE, KEYCARD_SHOW_WRONG);
    ask.held[2] = KEYCARD_HELD_MISSING;
    CHECK_EQ_U64(test, page_store_made(ask), 1);
    CHECK(test, page_store_is(0, "key_3", "https://keys.example.test/ui/vault/secrets/posting/edit/telegram-staff-bot-token"));
    ask.held[0] = KEYCARD_HELD_UNUSABLE;
    CHECK_EQ_U64(test, page_store_made(ask), 2);
    CHECK(test, page_store_is(0, "key_1", "https://keys.example.test/ui/vault/secrets/posting/edit/telegram-bot-token-test"));
}

static void t_page_store_too_long_gives_no_link(ctest_t *test) {
    const keycard_ask ask = page_store_ask(KEYCARD_OPEN, KEYCARD_HELD_MISSING, KEYCARD_SHOW_WRONG);
    char base[SCREENFRAME_LINK_BYTES];
    memset(base, 'a', sizeof base);
    core_str_t long_base = {base, sizeof base - 8};
    CHECK_EQ_U64(test, clubd_page_store_links(long_base, &ask, &page_store_room, page_store_links), 0);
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
            {"only_a_wanting_key_has_a_link", t_page_store_only_a_wanting_key_has_a_link},
            {"too_long_gives_no_link", t_page_store_too_long_gives_no_link},
            {"for_owners_only", t_page_store_is_for_owners_only})
