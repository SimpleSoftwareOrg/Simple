#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/keys_page.h"
#include "apps/club/clubd/keys_script.h"
#include "apps/club/clubd/keys_shell.h"
#include "apps/club/clubd/keys_style.h"
#include "apps/club/clubd/tests/keys_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum { KEYS_ROOM = 320, KEYS_LONGEST = 32, KEYS_CHANGED = CHANNELS_KEY_CHANGED, KEYS_PAGE_KIND = CHANNELS_KEY_PAGE };

static unsigned char room[KEYS_ROOM];

static keyserve_news news_of(keyserve_action action) {
    keyserve_news news = {.at_utc = 1800000000, .change = 3, .person = 7, .number = 1, .action = action, .is_set = true, .has_previous = true};
    memset(news.fingerprint, 0xAB, sizeof news.fingerprint);
    if (action == KEYSERVE_ACTION_REMOVED) {
        news.is_set = false;
        news.has_previous = false;
        memset(news.fingerprint, 0, sizeof news.fingerprint);
    }
    if (action == KEYSERVE_ACTION_MISSING_AT_START) news = (keyserve_news){.at_utc = 1800000000, .number = 1, .action = action};
    return news;
}

static void t_every_action_becomes_an_event_the_catalog_takes(ctest_t *test) {
    static const keyserve_action actions[] = {KEYSERVE_ACTION_SET, KEYSERVE_ACTION_BACK, KEYSERVE_ACTION_REMOVED,
                                              KEYSERVE_ACTION_FOUND_AT_START, KEYSERVE_ACTION_MISSING_AT_START};
    static const uint8_t numbers[] = {1, 2, 3, 5, 6};
    for (uint32_t index = 0; index < 5; index++) {
        keyserve_news news = news_of(actions[index]);
        channels_key_changed event;
        CHECK_EQ_U64(test, clubd_key_page.events.ops->changed(&news, room, sizeof room), 32);
        memcpy(&event, room, sizeof event);
        CHECK_EQ_U64(test, event.action, numbers[index]);
        CHECK_EQ_U64(test, event.key, 1);
        CHECK_EQ_U64(test, event.change, news.change);
        CHECK_EQ_U64(test, event.person, news.person);
        CHECK_EQ_I64(test, event.at_utc, 1800000000);
        CHECK(test, memcmp(event.fingerprint, news.fingerprint, 8) == 0);
        CHECK(test, clubd_key_page.events.ops->valid(KEYS_CHANGED, room, 32));
    }
}

static void refused(ctest_t *test, const keyserve_news *news) {
    CHECK_EQ_U64(test, clubd_key_page.events.ops->changed(news, room, sizeof room), 0);
}

static void t_an_event_that_breaks_a_rule_is_not_written(ctest_t *test) {
    keyserve_news news = news_of(KEYSERVE_ACTION_SET);
    news.person = 0;
    refused(test, &news);
    news = news_of(KEYSERVE_ACTION_REMOVED);
    news.is_set = true;
    refused(test, &news);
    news = news_of(KEYSERVE_ACTION_SET);
    news.at_utc = 0;
    refused(test, &news);
    news = news_of(KEYSERVE_ACTION_SET);
    news.action = (keyserve_action)7;
    refused(test, &news);
    news = news_of(KEYSERVE_ACTION_SET);
    CHECK_EQ_U64(test, clubd_key_page.events.ops->changed(&news, room, 31), 0);
}

static void t_a_key_number_fits_the_event_or_is_refused(ctest_t *test) {
    keyserve_news news = news_of(KEYSERVE_ACTION_SET);
    const keybook_rule *rules;
    size_t count = 0;
    news.number = 0;
    refused(test, &news);
    news.number = 33;
    refused(test, &news);
    news.number = 257;
    refused(test, &news);
    news.number = 32;
    CHECK_EQ_U64(test, clubd_key_page.events.ops->changed(&news, room, sizeof room), 32);
    rules = clubd_key_page.rules(&count);
    CHECK_EQ_U64(test, count, 3);
    for (size_t index = 0; index < count; index++) {
        CHECK(test, rules[index].number >= 1 && rules[index].number <= 32);
    }
}

static void t_an_address_becomes_an_event_and_so_does_none(ctest_t *test) {
    static const char address[] = "https://keys.example.org/keys";
    static char longest[258];
    CHECK_EQ_U64(test, clubd_key_page.events.ops->page(core_str_from_cstr(address), room, sizeof room), 8 + sizeof address - 1u);
    CHECK(test, clubd_key_page.events.ops->valid(KEYS_PAGE_KIND, room, 8 + sizeof address - 1u));
    CHECK(test, memcmp(room + 8, address, sizeof address - 1u) == 0);
    CHECK_EQ_U64(test, clubd_key_page.events.ops->page(core_str_from_cstr(""), room, sizeof room), 8);
    CHECK(test, clubd_key_page.events.ops->valid(KEYS_PAGE_KIND, room, 8));
    memset(longest, 'a', 257);
    CHECK_EQ_U64(test, clubd_key_page.events.ops->page(core_str_from_cstr(longest), room, sizeof room), 0);
    longest[256] = '\0';
    CHECK_EQ_U64(test, clubd_key_page.events.ops->page(core_str_from_cstr(longest), room, sizeof room), 264);
    CHECK(test, clubd_key_page.events.ops->valid(KEYS_PAGE_KIND, room, 264));
    CHECK_EQ_U64(test, clubd_key_page.events.ops->page(core_str_from_cstr("a b"), room, sizeof room), 0);
    CHECK_EQ_U64(test, clubd_key_page.events.ops->page(core_str_from_cstr(address), room, 8), 0);
}

static void t_bytes_the_catalog_refuses_are_not_valid(ctest_t *test) {
    keyserve_news news = news_of(KEYSERVE_ACTION_SET);
    CHECK_EQ_U64(test, clubd_key_page.events.ops->changed(&news, room, sizeof room), 32);
    CHECK(test, !clubd_key_page.events.ops->valid(KEYS_CHANGED, room, 31));
    CHECK(test, !clubd_key_page.events.ops->valid(KEYS_PAGE_KIND, room, 32));
    CHECK(test, !clubd_key_page.events.ops->valid(0, room, 32));
    room[24] = 33;
    CHECK(test, !clubd_key_page.events.ops->valid(KEYS_CHANGED, room, 32));
    room[24] = 1;
    room[31] = 1;
    CHECK(test, !clubd_key_page.events.ops->valid(KEYS_CHANGED, room, 32));
}

static void t_the_three_page_files_are_served_whole(ctest_t *test) {
    CHECK(test, clubd_root_config.key_page == &clubd_key_page);
    CHECK_EQ_U64(test, clubd_key_page.page.len, clubd_keys_page_len);
    CHECK_EQ_U64(test, clubd_key_page.script.len, clubd_keys_script_len);
    CHECK_EQ_U64(test, clubd_key_page.style.len, clubd_keys_style_len);
    CHECK(test, clubd_key_page.page.bytes == clubd_keys_page);
    CHECK(test, clubd_key_page.script.bytes == clubd_keys_script);
    CHECK(test, clubd_key_page.style.bytes == clubd_keys_style);
    CHECK_EQ_U64(test, clubd_key_page.shell.len, clubd_keys_shell_len);
    CHECK(test, clubd_key_page.shell.bytes == clubd_keys_shell);
    CHECK(test, clubd_key_page.screen.write != NULL);
}

static uint16_t keys_get(const char *start) {
    keys_kit_ask ask = {start, "wrong_audience", "https://keys.example.org", NULL, ""};
    return keys_kit_ask_page(&ask);
}

static bool keys_replied(const char *words) {
    return strstr(keys_kit_reply, words) != NULL;
}

static bool keys_set_twice(void) {
    return keys_kit_start() && keys_kit_change("PUT", "", keys_kit_first) == 200 && keys_kit_change("PUT", "", keys_kit_second) == 200;
}

static void t_an_owner_gets_the_screen_and_no_value_is_in_it(ctest_t *test) {
    CHECK(test, keys_set_twice());
    CHECK_EQ_U64(test, keys_get("GET /keys/screen"), 200);
    CHECK(test, keys_replied("createSurface") && keys_replied("updateComponents"));
    CHECK(test, keys_replied("Telegram bot token, live") && keys_replied("Set by you on "));
    CHECK(test, !keys_replied("zz-invented-") && !keys_replied("1000000002:"));
    CHECK(test, clubd_kit_stopped());
}

static void t_the_screen_read_again_brings_data_alone(ctest_t *test) {
    CHECK(test, keys_set_twice());
    CHECK_EQ_U64(test, keys_get("GET /keys/screen/again"), 200);
    CHECK(test, !keys_replied("createSurface") && keys_replied("updateDataModel"));
    CHECK(test, !keys_replied("zz-invented-") && !keys_replied("1000000002:"));
    CHECK(test, clubd_kit_stopped());
}

static void t_the_page_files_come_with_the_content_policy(ctest_t *test) {
    static const char hash[] = "style-src 'self' 'sha256-wWTPfh8lqGPmQYpjl/NBs/vuOlWkMcWNUo/aownqFNQ='";
    CHECK(test, keys_kit_start());
    CHECK_EQ_U64(test, keys_get("GET /keys/shell.js"), 200);
    CHECK(test, keys_replied("export async function openShell("));
    CHECK(test, core_str_find(hostsim_answer_of(&clubd_kit_sim, 1), core_str_from_cstr(hash)) != CORE_NPOS);
    CHECK(test, clubd_kit_stopped());
}

static void t_who_is_no_owner_gets_no_screen(ctest_t *test) {
    CHECK(test, keys_kit_start());
    CHECK(test, keys_kit_credentials("caller03@example.org", keys_kit_lines) && keys_kit_restart());
    CHECK_EQ_U64(test, keys_get("GET /keys/screen"), 403);
    CHECK(test, !keys_replied("Telegram") && !keys_replied("createSurface"));
    CHECK(test, clubd_kit_stopped());
}

static char longest_text[KEYBOOK_TEXT_MAX + 1];
static char longest_email[EDGETOKEN_EMAIL_BYTES];
static keybook_rule longest_rules[KEYS_LONGEST];
static keyserve_row longest_rows[KEYS_LONGEST];
static char longest_screen[KEYSERVE_TEXT_BYTES];
static _Alignas(16) unsigned char longest_room[KEYSERVE_ROOM_BYTES];

static void longest_row(uint32_t index, bool set) {
    longest_rules[index] = (keybook_rule){.number = UINT32_MAX - index, .form = KEYBOOK_FORM_SHORT_SECRET,
                                          .account = KEYBOOK_ACCOUNT_LIVE, .service = longest_text, .title = longest_text,
                                          .hint = longest_text};
    longest_rows[index] = (keyserve_row){.rule = &longest_rules[index], .found = true};
    longest_rows[index].fact = (keybook_fact){.change = UINT32_MAX, .person = UINT32_MAX,
                                              .seconds = 1800000000u, .source = KEYBOOK_SOURCE_PERSON, .set = set,
                                              .has_previous = set};
}

static size_t longest_length(ctest_t *test, bool set) {
    keyserve_view view = {.email = {longest_email, sizeof longest_email - 1u},
                          .run = core_str_from_cstr("00112233445566778899aabbccddeeff"), .person = 7u, .rows = longest_rows,
                          .row_count = KEYS_LONGEST, .room = longest_room, .room_bytes = sizeof longest_room};
    core_buf_t text;
    memset(longest_text, 'w', KEYBOOK_TEXT_MAX);
    memset(longest_email, 'm', sizeof longest_email - 1u);
    for (uint32_t index = 0; index < KEYS_LONGEST; index++) longest_row(index, set);
    CHECK(test, core_buf_init(&text, longest_screen, sizeof longest_screen));
    CHECK(test, clubd_key_page.screen.write(clubd_key_page.screen.context, &view, &text));
    return core_buf_len(&text);
}

static void t_the_longest_list_of_keys_fits_the_room_of_the_server(ctest_t *test) {
    size_t all_set = longest_length(test, true);
    size_t none_set = longest_length(test, false);
    CHECK(test, all_set > 0 && all_set < KEYSERVE_TEXT_BYTES);
    CHECK(test, none_set > 0 && none_set < KEYSERVE_TEXT_BYTES);
}

CTEST_SUITE("clubd_keys",
            {"every_action_becomes_an_event_the_catalog_takes", t_every_action_becomes_an_event_the_catalog_takes},
            {"an_event_that_breaks_a_rule_is_not_written", t_an_event_that_breaks_a_rule_is_not_written},
            {"a_key_number_fits_the_event_or_is_refused", t_a_key_number_fits_the_event_or_is_refused},
            {"an_address_becomes_an_event_and_so_does_none", t_an_address_becomes_an_event_and_so_does_none},
            {"bytes_the_catalog_refuses_are_not_valid", t_bytes_the_catalog_refuses_are_not_valid},
            {"the_three_page_files_are_served_whole", t_the_three_page_files_are_served_whole},
            {"an_owner_gets_the_screen_and_no_value_is_in_it", t_an_owner_gets_the_screen_and_no_value_is_in_it},
            {"the_screen_read_again_brings_data_alone", t_the_screen_read_again_brings_data_alone},
            {"the_page_files_come_with_the_content_policy", t_the_page_files_come_with_the_content_policy},
            {"who_is_no_owner_gets_no_screen", t_who_is_no_owner_gets_no_screen},
            {"the_longest_list_of_keys_fits", t_the_longest_list_of_keys_fits_the_room_of_the_server})
