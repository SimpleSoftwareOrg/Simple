#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "ctest/ctest.h"

static const char KEYS_LINES[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"
                                 "PAGE_LINKS=store=https://store.example.org;site=https://www.example.org\n";
static const char KEYS_UNLINKED[] = "PAGE_BLOCKS=on\nPAGE_LINKS=site=https://www.example.org\n";
static const char *const KEYS_SECRETS[] = {"The keys are locked", "Keys for posting", "key is missing", "keys are missing", "store.example.org", "Unlock"};

static bool keys_say(const char *address, const char *words) {
    return posts_kit_look(address, "page01") && page_kit_says(words);
}

static bool keys_club(ctest_t *test, const char *lines) {
    bool ready = store_kit_club(lines);
    CHECK(test, ready);
    return ready;
}

static size_t keys_place(const char *words) {
    const char *found = strstr(page_kit_reply, words);
    return found == NULL ? 0 : (size_t)(found - page_kit_reply);
}

static void t_all_there_is_calm_below_the_posts_and_not_on_tonight(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    CHECK(test, keys_say("/posts", "All keys are there."));
    CHECK(test, page_kit_says("https://store.example.org/ui/vault/secrets/posting/edit/telegram-staff-bot-token"));
    CHECK(test, !page_kit_says("Unlock") && !page_kit_says("Add the key"));
    CHECK(test, keys_place("All keys are there.") > keys_place("Paper Lanterns"));
    CHECK(test, posts_kit_look("/", "page01") && !page_kit_says("Keys for posting"));
}

static void t_locked_is_above_the_posts_and_on_tonight_until_it_is_open(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.sealed = true;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/posts", "The keys are locked"));
    CHECK(test, page_kit_says("https://store.example.org/ui/vault/unseal") && !page_kit_says("/secrets/posting/"));
    CHECK(test, keys_place("The keys are locked") < keys_place("Paper Lanterns"));
    CHECK(test, keys_say("/", "The keys are locked"));
    store_kit_made.sealed = false;
    CHECK(test, store_kit_settle());
    CHECK(test, posts_kit_look("/", "page01") && !page_kit_says("The keys are locked"));
    CHECK(test, keys_say("/posts", "All keys are there."));
}

static void t_a_key_that_no_channel_uses_is_missing_on_posts_only(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/posts", "Posts to the Telegram staff group wait until it is added."));
    CHECK(test, page_kit_says("Add the key"));
    CHECK(test, posts_kit_look("/", "page01") && !page_kit_says("key is missing"));
    store_kit_made.entries[STORE_KIT_LIVE].there = false;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/posts", "2 keys are missing") && !page_kit_says("Add the key"));
    CHECK(test, keys_say("/", "2 keys are missing"));
}

static void t_away_has_no_button(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.down = true;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/", "The keys cannot be reached") && !page_kit_says("store.example.org"));
    CHECK(test, keys_say("/posts", "The keys cannot be reached") && !page_kit_says("store.example.org"));
}

static void t_without_an_address_there_is_no_button(ctest_t *test) {
    if (!keys_club(test, KEYS_UNLINKED)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/posts", "Telegram, staff group: key missing") && !page_kit_says("Add the key"));
}

static void keys_nothing_for(ctest_t *test, const char *token) {
    static const char *const pages[] = {"/", "/posts", "/menu", "/nights"};
    for (size_t page = 0; page < sizeof pages / sizeof pages[0]; page++) {
        (void)posts_kit_look(pages[page], token);
        for (size_t index = 0; index < sizeof KEYS_SECRETS / sizeof KEYS_SECRETS[0]; index++) {
            CHECK_EQ_STR(test, page_kit_says(KEYS_SECRETS[index]) ? KEYS_SECRETS[index] : "", "");
        }
    }
}

static void keys_nothing_for_others(ctest_t *test) {
    keys_nothing_for(test, "page02");
    keys_nothing_for(test, "service_reader");
    keys_nothing_for(test, "caller01");
}

static void t_nobody_but_an_owner_learns_of_the_store(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    keys_nothing_for_others(test);
    store_kit_made.entries[STORE_KIT_LIVE].there = false;
    CHECK(test, store_kit_settle());
    keys_nothing_for_others(test);
    store_kit_made.sealed = true;
    CHECK(test, store_kit_settle());
    keys_nothing_for_others(test);
}

CTEST_SUITE("page_keys",
            {"all_there", t_all_there_is_calm_below_the_posts_and_not_on_tonight},
            {"locked", t_locked_is_above_the_posts_and_on_tonight_until_it_is_open},
            {"missing", t_a_key_that_no_channel_uses_is_missing_on_posts_only},
            {"away", t_away_has_no_button},
            {"without_an_address", t_without_an_address_there_is_no_button},
            {"nobody_but_an_owner", t_nobody_but_an_owner_learns_of_the_store})
