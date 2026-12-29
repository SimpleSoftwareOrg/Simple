#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "ctest/ctest.h"

enum { KEYS_REPLY_KEPT = 2048 };

static const char KEYS_LINES[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"
                                 "PAGE_LINKS=store=https://store.example.org;site=https://www.example.org\n";
static const char KEYS_UNLINKED[] = "PAGE_BLOCKS=on\nPAGE_LINKS=site=https://www.example.org\n";
static const char *const KEYS_SECRETS[] = {"The keys are locked", "keys there", "key is missing", "keys are missing", "store.example.org", "Unlock"};

static bool keys_say(const char *address, const char *words) {
    return posts_kit_look(address, "page01") && page_kit_says(words);
}

static bool keys_club(ctest_t *test, const char *lines) {
    bool ready = store_kit_club(lines);
    CHECK(test, ready);
    return ready;
}

static bool keys_fit(void) {
    return !page_kit_says("too long");
}

static void keys_all(ctest_t *test, const char *address, const char *const *words, size_t count) {
    CHECK(test, posts_kit_look(address, "page01") && keys_fit());
    for (size_t index = 0; index < count; index++) {
        bool absent = words[index][0] == '!';
        CHECK_EQ_STR(test, page_kit_says(absent ? words[index] + 1 : words[index]) == absent ? words[index] : "", "");
    }
}

static size_t keys_place(const char *words) {
    const char *found = strstr(page_kit_reply, words);
    return found == NULL ? 0 : (size_t)(found - page_kit_reply);
}

static void t_all_there_is_calm_below_the_posts_and_not_on_tonight(ctest_t *test) {
    static const char *const posts[] = {"3 keys there", "https://store.example.org/ui/vault/secrets/posting/list", "!Unlock", "!add the key"};
    static const char *const tonight[] = {"!keys there", "!store.example.org"};
    if (!keys_club(test, KEYS_LINES)) return;
    keys_all(test, "/posts", posts, sizeof posts / sizeof posts[0]);
    CHECK(test, keys_place("3 keys there") > keys_place("Paper Lanterns"));
    keys_all(test, "/", tonight, sizeof tonight / sizeof tonight[0]);
}

static void t_locked_is_above_the_posts_and_on_tonight_until_it_is_open(ctest_t *test) {
    static const char *const locked[] = {"The keys are locked", "https://store.example.org/ui/vault/unseal", "!/secrets/posting/"};
    static const char *const open[] = {"!The keys are locked"};
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.sealed = true;
    CHECK(test, store_kit_settle());
    keys_all(test, "/posts", locked, sizeof locked / sizeof locked[0]);
    CHECK(test, keys_place("The keys are locked") < keys_place("Paper Lanterns"));
    keys_all(test, "/", locked, sizeof locked / sizeof locked[0]);
    store_kit_made.sealed = false;
    CHECK(test, store_kit_settle());
    keys_all(test, "/", open, sizeof open / sizeof open[0]);
    CHECK(test, keys_say("/posts", "3 keys there"));
}

static void t_a_key_that_no_channel_uses_is_missing_on_posts_only(ctest_t *test) {
    static const char *const posts[] = {"No messages to the Telegram staff group until it is added.", "Telegram, staff group: add the key", "2 keys there",
                                        "posting/edit/telegram-staff-bot-token", "!posting/edit/telegram-bot-token"};
    static const char *const tonight[] = {"!key is missing", "!store.example.org"};
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    CHECK(test, store_kit_settle());
    keys_all(test, "/posts", posts, sizeof posts / sizeof posts[0]);
    keys_all(test, "/", tonight, sizeof tonight / sizeof tonight[0]);
}

static void t_tonight_asks_only_for_the_key_in_use(ctest_t *test) {
    static const char *const posts[] = {"2 keys are missing", "Telegram: add the key", "Telegram, staff group: add the key", "1 key there"};
    static const char *const tonight[] = {"1 key is missing", "Add the key",
                                          "Posts to Telegram wait until it is added. Posts up to 6 hours late then go out at once.",
                                          "posting/edit/telegram-bot-token\"", "!staff-bot-token"};
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    store_kit_made.entries[STORE_KIT_LIVE].there = false;
    CHECK(test, store_kit_settle());
    keys_all(test, "/posts", posts, sizeof posts / sizeof posts[0]);
    keys_all(test, "/", tonight, sizeof tonight / sizeof tonight[0]);
}

static void t_away_has_no_button(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.down = true;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/", "Load the page again in a few minutes.") && !page_kit_says("store.example.org") && keys_fit());
    CHECK(test, keys_say("/posts", "The keys cannot be reached") && !page_kit_says("store.example.org") && keys_fit());
}

static void t_without_an_address_there_is_no_button(ctest_t *test) {
    if (!keys_club(test, KEYS_UNLINKED)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/posts", "Telegram, staff group: key missing") && !page_kit_says("dd the key") && keys_fit());
}

static void t_no_other_block_gives_way_in_a_wide_window(ctest_t *test) {
    static const char *const pages[] = {"/look?at=/&wide=1280&line=38", "/look?at=/posts&wide=1280&line=38"};
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    store_kit_made.entries[STORE_KIT_LIVE].there = false;
    CHECK(test, store_kit_settle());
    for (size_t page = 0; page < sizeof pages / sizeof pages[0]; page++) {
        clubd_kit_sim.client_count = 0;
        CHECK_EQ_U64(test, page_kit_get(pages[page], "page01"), 200);
        CHECK(test, page_kit_says("missing") && keys_fit());
    }
}

static void keys_nothing_for(ctest_t *test, const char *token) {
    static const char *const pages[] = {"/", "/posts", "/menu", "/nights"};
    uint32_t answered = 0;
    for (size_t page = 0; page < sizeof pages / sizeof pages[0]; page++) {
        answered += posts_kit_look(pages[page], token) ? 1u : 0u;
        CHECK(test, page_kit_reply[0] != '\0');
        for (size_t index = 0; index < sizeof KEYS_SECRETS / sizeof KEYS_SECRETS[0]; index++) {
            CHECK_EQ_STR(test, page_kit_says(KEYS_SECRETS[index]) ? KEYS_SECRETS[index] : "", "");
        }
    }
    CHECK(test, answered > 0u);
}

static void keys_nothing_in_any_state(ctest_t *test, const char *token) {
    keys_nothing_for(test, token);
    store_kit_made.entries[STORE_KIT_LIVE].there = false;
    CHECK(test, store_kit_settle());
    keys_nothing_for(test, token);
    store_kit_made.sealed = true;
    CHECK(test, store_kit_settle());
    keys_nothing_for(test, token);
}

static void t_staff_learn_nothing_of_the_store(ctest_t *test) {
    if (keys_club(test, KEYS_LINES)) keys_nothing_in_any_state(test, "page02");
}

static void t_the_look_only_login_learns_nothing_of_the_store(ctest_t *test) {
    if (!keys_club(test, KEYS_LINES)) return;
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    keys_nothing_in_any_state(test, "service_reader");
}

static void t_a_token_gets_no_page_and_no_read_of_the_card(ctest_t *test) {
    static char unknown[KEYS_REPLY_KEPT];
    if (!keys_club(test, KEYS_LINES)) return;
    CHECK(test, !posts_kit_look("/posts", "caller01") && !page_kit_says("store") && !page_kit_says("keys there"));
    CHECK(test, !keys_kit_call("caller01", "posting", "\"action\":\"key_stare\""));
    CHECK(test, snprintf(unknown, sizeof unknown, "%s", keys_kit_reply) > 0);
    CHECK(test, !keys_kit_call("caller01", "posting", "\"action\":\"key_store\""));
    char *name = strstr(unknown, "key_stare");
    if (name != NULL) memcpy(name, "key_store", strlen("key_store"));
    CHECK_EQ_STR(test, keys_kit_reply, unknown);
}

CTEST_SUITE("page_keys",
            {"all_there", t_all_there_is_calm_below_the_posts_and_not_on_tonight},
            {"locked", t_locked_is_above_the_posts_and_on_tonight_until_it_is_open},
            {"missing", t_a_key_that_no_channel_uses_is_missing_on_posts_only},
            {"in_use", t_tonight_asks_only_for_the_key_in_use},
            {"away", t_away_has_no_button},
            {"without_an_address", t_without_an_address_there_is_no_button},
            {"no_other_block_gives_way", t_no_other_block_gives_way_in_a_wide_window},
            {"staff_learn_nothing", t_staff_learn_nothing_of_the_store},
            {"the_look_only_login_learns_nothing", t_the_look_only_login_learns_nothing_of_the_store},
            {"a_token_gets_nothing", t_a_token_gets_no_page_and_no_read_of_the_card})
