#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { KEYS_REPLY_KEPT = 2048, KEYS_PAGES = 4, KEYS_STATES = 4 };

static const char KEYS_LINES[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"
                                 "PAGE_LINKS=store=https://store.example.org;site=https://www.example.org\n";
static const char KEYS_UNLINKED[] = "PAGE_BLOCKS=on\nPAGE_LINKS=site=https://www.example.org\n";
static const char *const KEYS_SECRETS[] = {"The keys are locked", "keys there", "key is missing", "store.example.org", "Unlock", "there_count",
                                           "missing_count", "staff_state", "\"store\":\""};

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
    static const char *const posts[] = {"\"there_count\":3,\"unseen_count\":0", "https://store.example.org/ui/vault/secrets/posting/list", "!Unlock",
                                        "!posting/edit/"};
    static const char *const tonight[] = {"!there_count", "!store.example.org"};
    if (!keys_club(test, KEYS_LINES)) return;
    keys_all(test, "/posts", posts, sizeof posts / sizeof posts[0]);
    CHECK(test, keys_place("\"there_count\":3,") > keys_place("Paper Lanterns"));
    keys_all(test, "/", tonight, sizeof tonight / sizeof tonight[0]);
}

static void t_locked_is_above_the_posts_and_on_tonight_until_it_is_open(ctest_t *test) {
    static const char *const locked[] = {"\"store\":\"locked\",\"linked\":true,", "https://store.example.org/ui/vault/unseal", "!/secrets/posting/"};
    static const char *const open[] = {"!\"store\":\"locked\""};
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.sealed = true;
    CHECK(test, store_kit_settle());
    keys_all(test, "/posts", locked, sizeof locked / sizeof locked[0]);
    CHECK(test, keys_place("\"store\":\"locked\"") < keys_place("Paper Lanterns"));
    keys_all(test, "/", locked, sizeof locked / sizeof locked[0]);
    store_kit_made.sealed = false;
    CHECK(test, store_kit_settle());
    keys_all(test, "/", open, sizeof open / sizeof open[0]);
    CHECK(test, keys_say("/posts", "\"there_count\":3,"));
}

static void t_a_key_that_no_channel_uses_is_missing_on_posts_only(ctest_t *test) {
    static const char *const posts[] = {"\"missing_count\":1,\"unusable_count\":0,\"refused_count\":0,\"there_count\":2,",
                                        "\"posts_wait\":\"none\",\"waiting\":\"staff\",\"first_state\":\"missing\",",
                                        "posting/edit/telegram-staff-bot-token", "!posting/edit/telegram-bot-token"};
    static const char *const tonight[] = {"!missing_count", "!store.example.org"};
    if (!keys_club(test, KEYS_LINES)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    CHECK(test, store_kit_settle());
    keys_all(test, "/posts", posts, sizeof posts / sizeof posts[0]);
    keys_all(test, "/", tonight, sizeof tonight / sizeof tonight[0]);
}

static void t_tonight_asks_only_for_the_key_in_use(ctest_t *test) {
    static const char *const posts[] = {"\"missing_count\":2,\"unusable_count\":0,\"refused_count\":0,\"there_count\":1,", "\"posts_wait\":\"channel\",",
                                        "posting/edit/telegram-bot-token", "posting/edit/telegram-staff-bot-token"};
    static const char *const tonight[] = {"\"late_count\":6,\"late_unit\":\"hours\",", "\"missing_count\":1,",
                                          "\"posts_wait\":\"channel\",\"waiting\":\"posts\",\"off\":\"none\",", "\"staff_state\":null",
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
    CHECK(test, keys_say("/", "\"store\":\"away\"") && !page_kit_says("store.example.org") && keys_fit());
    CHECK(test, keys_say("/posts", "\"store\":\"away\"") && !page_kit_says("store.example.org") && keys_fit());
}

static void t_without_an_address_there_is_no_button(ctest_t *test) {
    if (!keys_club(test, KEYS_UNLINKED)) return;
    store_kit_made.entries[STORE_KIT_STAFF].there = false;
    CHECK(test, store_kit_settle());
    CHECK(test, keys_say("/posts", "\"linked\":false,") && page_kit_says("\"staff_state\":\"missing\"") && !page_kit_says("posting/edit/") && keys_fit());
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
        CHECK(test, page_kit_says("\"missing_count\":") && keys_fit());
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

static bool keys_sums(const char *token, uint8_t sums[KEYS_PAGES][SHA256_BYTES]) {
    static const char *const pages[KEYS_PAGES] = {"/", "/posts", "/menu", "/nights"};
    for (size_t page = 0; page < KEYS_PAGES; page++) {
        (void)posts_kit_look(pages[page], token);
        if (page_kit_reply[0] == '\0' || !sha256_of(page_kit_reply, strlen(page_kit_reply), sums[page])) return false;
    }
    return true;
}

static void keys_state(uint32_t state) {
    store_kit_made.entries[STORE_KIT_LIVE].there = state != 1;
    store_kit_made.entries[STORE_KIT_STAFF].there = state != 1;
    store_kit_made.sealed = state == 2;
    store_kit_made.down = state == 3;
}

static bool keys_course(ctest_t *test, bool changing, uint8_t sums[KEYS_STATES][KEYS_PAGES][SHA256_BYTES]) {
    if (!keys_club(test, KEYS_LINES)) return false;
    for (uint32_t state = 0; state < KEYS_STATES; state++) {
        keys_state(changing ? state : 0);
        if (!store_kit_settle() || !keys_sums("page02", sums[state])) return false;
    }
    return true;
}

static void t_staff_cannot_tell_what_state_the_keys_are_in(ctest_t *test) {
    static uint8_t calm[KEYS_STATES][KEYS_PAGES][SHA256_BYTES];
    static uint8_t changing[KEYS_STATES][KEYS_PAGES][SHA256_BYTES];
    CHECK(test, keys_course(test, false, calm) && keys_course(test, true, changing));
    for (uint32_t state = 0; state < KEYS_STATES; state++) {
        for (uint32_t page = 0; page < KEYS_PAGES; page++) CHECK(test, memcmp(calm[state][page], changing[state][page], SHA256_BYTES) == 0);
    }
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
    CHECK(test, !posts_kit_look("/posts", "caller01") && !page_kit_says("store") && !page_kit_says("there_count"));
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
            {"staff_cannot_tell_the_state", t_staff_cannot_tell_what_state_the_keys_are_in},
            {"the_look_only_login_learns_nothing", t_the_look_only_login_learns_nothing_of_the_store},
            {"a_token_gets_nothing", t_a_token_gets_no_page_and_no_read_of_the_card})
