#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { PEOPLE_FACTS = 18, PEOPLE_PAGES = 12, PEOPLE_CALLS = 13, PEOPLE_ARTICLES = 4, PEOPLE_TARGET_BYTES = 128, PEOPLE_WORDS_BYTES = 1024 };

typedef struct people_ask {
    const char *words;
    uint32_t article;
} people_ask;

static const char PEOPLE_ON[] = "PAGE_BLOCKS=on\n";
static const char PEOPLE_VIEWED[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n";
static const char *const people_facts[PEOPLE_FACTS] = {
    "Long drinks", "Beer", "Stock: Spirits", "Paper Moon", "Amber Ale", "6.50", "4.50", "12.34", "House gin", "50 ml",
    "Closing the bar", "Wipe the counter.", "The safe", "Behind the mirror.", "Old way out", "Through the yard.", "Changing a barrel", "Turn the tap."};
static const char *const people_on_a_page[PEOPLE_FACTS] = {
    [5] = "_cents\":650,", [6] = "_cents\":450,", [7] = "_cents\":1234,", [9] = "\"amount_milli\":50000,"};
static const people_ask people_pages[PEOPLE_PAGES] = {
    {"/bar", 0}, {"/bar/group/10", 0}, {"/bar/group/20", 0}, {"/bar/group/60", 0}, {"/bar/101", 0}, {"/bar/104", 0}, {"/bar/501", 0},
    {"/knowhow", 0}, {"/knowhow/%u", 1}, {"/knowhow/%u", 2}, {"/knowhow/%u", 3}, {"/knowhow/%u", 4}};
static const char *const people_tools[PEOPLE_CALLS] = {"pos", "pos", "pos", "pos", "recipes", "recipes", "knowhow", "knowhow", "knowhow", "knowhow",
                                                       "knowhow", "knowhow", "knowhow"};
static const people_ask people_calls[PEOPLE_CALLS] = {
    {"\"action\":\"list_categories\"", 0}, {"\"action\":\"list_products\"", 0}, {"\"action\":\"list_products\",\"category\":\"60\"", 0},
    {"\"action\":\"check_changes\"", 0}, {"\"action\":\"get\",\"product\":\"101\"", 0}, {"\"action\":\"get\",\"product\":\"104\"", 0},
    {"\"action\":\"list\"", 0}, {"\"action\":\"list\",\"archived\":true", 0}, {"\"action\":\"list\",\"to_read\":true", 0},
    {"\"action\":\"get\",\"article\":%u", 1}, {"\"action\":\"get\",\"article\":%u", 2}, {"\"action\":\"get\",\"article\":%u", 3},
    {"\"action\":\"get\",\"article\":%u", 4}};

static uint32_t people_articles[PEOPLE_ARTICLES];
static bool people_on_page[PEOPLE_FACTS];
static bool people_in_claude[PEOPLE_FACTS];
static char people_target[PEOPLE_TARGET_BYTES];
static char people_words[PEOPLE_WORDS_BYTES];
static char people_kept[PEOPLE_PAGES][PAGE_KIT_REPLY_BYTES];

static bool people_target_of(const char *before, const people_ask *ask, const char *after) {
    core_buf_t text;
    core_str_t head = core_str_from_cstr(ask->words);
    if (!core_buf_init(&text, people_target, sizeof people_target)) return false;
    if (ask->article > 0) head.len -= 2;
    core_buf_put_str(&text, core_str_from_cstr(before));
    core_buf_put_str(&text, head);
    if (ask->article > 0) core_buf_put_u64(&text, people_articles[ask->article - 1]);
    core_buf_put_str(&text, core_str_from_cstr(after));
    return !core_buf_overflow(&text);
}

static bool people_get(const people_ask *page, const char *token) {
    return people_target_of("/look?at=", page, "&wide=412&line=38") && page_kit_get(people_target, token) == 200;
}

static bool people_call(const char *token, const char *arguments, uint32_t article) {
    const people_ask ask = {.words = arguments, .article = article};
    return people_target_of("", &ask, "") && keys_kit_call(token, "knowhow", people_target);
}

static bool people_write_articles(void) {
    static const char *const written[PEOPLE_ARTICLES] = {
        "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\"",
        "\"action\":\"create\",\"title\":\"The safe\",\"body\":\"Behind the mirror.\",\"access\":\"owners\"",
        "\"action\":\"create\",\"title\":\"Old way out\",\"body\":\"Through the yard.\"",
        "\"action\":\"create\",\"title\":\"Changing a barrel\",\"body\":\"Turn the tap.\""};
    for (uint32_t index = 0; index < PEOPLE_ARTICLES; index++) {
        if (!keys_kit_call("caller01", "knowhow", written[index])) return false;
        const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
        if (book == NULL || book->count != index + 1) return false;
        people_articles[index] = book->articles[index].article;
    }
    return people_call("caller01", "\"action\":\"archive\",\"article\":%u", 3) &&
           people_call("caller01", "\"action\":\"require\",\"everyone\":true,\"article\":%u", 4);
}

static bool people_new_price(void) {
    return keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234");
}

static bool people_club(const char *lines) {
    return till_kit_club(lines) && people_write_articles();
}

static void people_note(bool *facts, const char *answer, const char *const *said) {
    for (uint32_t index = 0; index < PEOPLE_FACTS; index++) {
        const char *words = said != NULL && said[index] != NULL ? said[index] : people_facts[index];
        facts[index] = facts[index] || strstr(answer, words) != NULL;
    }
}

static bool people_gather(const char *page_token, const char *claude_token) {
    memset(people_on_page, 0, sizeof people_on_page);
    memset(people_in_claude, 0, sizeof people_in_claude);
    for (uint32_t index = 0; index < PEOPLE_PAGES; index++) {
        if (!people_get(&people_pages[index], page_token)) return false;
        people_note(people_on_page, page_kit_reply, people_on_a_page);
    }
    for (uint32_t index = 0; index < PEOPLE_CALLS && claude_token != NULL; index++) {
        if (!people_target_of("", &people_calls[index], "")) return false;
        (void)keys_kit_call(claude_token, people_tools[index], people_target);
        people_note(people_in_claude, keys_kit_reply, NULL);
    }
    return true;
}

static const char *people_facts_where(bool page, bool claude) {
    core_buf_t text;
    if (!core_buf_init(&text, people_words, sizeof people_words)) return "no room";
    for (uint32_t index = 0; index < PEOPLE_FACTS; index++) {
        if (people_on_page[index] != page || people_in_claude[index] != claude) continue;
        core_buf_put_str(&text, core_str_from_cstr(core_buf_len(&text) > 0 ? ", " : ""));
        core_buf_put_str(&text, core_str_from_cstr(people_facts[index]));
    }
    return core_buf_overflow(&text) ? "no room" : core_buf_cstr(&text);
}

static void t_staff_get_no_more_than_from_claude_but_the_tills_price(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON) && people_new_price());
    CHECK(test, people_gather("page02", "caller02"));
    CHECK_EQ_STR(test, people_facts_where(true, false), "4.50");
    CHECK_EQ_STR(test, people_facts_where(false, true), "12.34");
    CHECK_EQ_STR(test, people_facts_where(false, false), "The safe, Behind the mirror.");
}

static void t_an_owner_gets_no_more_than_from_claude_but_the_tills_price(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON) && people_new_price());
    CHECK(test, people_gather("page01", "caller01"));
    CHECK_EQ_STR(test, people_facts_where(true, false), "4.50");
    CHECK_EQ_STR(test, people_facts_where(false, true), "");
    CHECK_EQ_STR(test, people_facts_where(false, false), "");
}

static void t_a_removed_person_gets_nothing_on_either_way(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON) && people_new_price());
    CHECK(test, people_gather("page05", "caller05"));
    CHECK_EQ_STR(test, people_facts_where(true, false), "");
    CHECK_EQ_STR(test, people_facts_where(true, true), "");
    CHECK_EQ_STR(test, people_facts_where(false, true), "");
    CHECK(test, page_kit_says("This sign-in is not known here."));
}

static void t_an_unknown_person_gets_nothing_until_claude_has_added_them(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON) && people_new_price());
    uint32_t known = page_kit_people_known();
    CHECK(test, people_gather("page06", NULL));
    CHECK_EQ_STR(test, people_facts_where(true, false), "");
    CHECK(test, page_kit_says("This sign-in is not known here."));
    CHECK_EQ_U64(test, page_kit_people_known(), known);
    CHECK(test, keys_kit_call("caller06", "pos", "\"action\":\"list_products\"") && keys_kit_found("Paper Moon") > 0);
    CHECK_EQ_U64(test, page_kit_people_known(), known + 1);
    CHECK(test, people_gather("page06", "caller06"));
    CHECK_EQ_STR(test, people_facts_where(true, false), "4.50");
    CHECK_EQ_STR(test, people_facts_where(false, false), "The safe, Behind the mirror.");
}

static bool people_page_is_closed(void) {
    return page_kit_says("There is no such page") || page_kit_says("\"confirm\":\"tell\"") || page_kit_says("Not for this login");
}

static void t_the_viewer_sees_what_an_owner_sees(ctest_t *test) {
    static const uint32_t asked[] = {0, 1, 2, 4, 5, 7, 8, 9};
    static bool owner_sees[PEOPLE_FACTS];
    CHECK(test, people_club(PEOPLE_VIEWED));
    memset(owner_sees, 0, sizeof owner_sees);
    for (uint32_t index = 0; index < sizeof asked / sizeof asked[0]; index++) {
        CHECK(test, people_get(&people_pages[asked[index]], "page01"));
        people_note(owner_sees, page_kit_reply, people_on_a_page);
    }
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    memset(people_on_page, 0, sizeof people_on_page);
    for (uint32_t index = 0; index < sizeof asked / sizeof asked[0]; index++) {
        CHECK(test, people_get(&people_pages[asked[index]], "service_reader"));
        people_note(people_on_page, page_kit_reply, people_on_a_page);
        CHECK(test, !people_page_is_closed());
    }
    CHECK_EQ_MEM(test, people_on_page, sizeof people_on_page, owner_sees, sizeof owner_sees);
    CHECK(test, people_on_page[3] && people_on_page[13]);
}

static void t_staff_cannot_tell_that_a_new_price_waits(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON));
    for (uint32_t index = 0; index < PEOPLE_PAGES; index++) {
        CHECK(test, people_get(&people_pages[index], "page02"));
        memcpy(people_kept[index], page_kit_reply, sizeof people_kept[index]);
    }
    CHECK(test, people_new_price());
    for (uint32_t index = 0; index < PEOPLE_PAGES; index++) {
        CHECK(test, people_get(&people_pages[index], "page02"));
        CHECK_EQ_STR(test, page_kit_reply, people_kept[index]);
    }
    CHECK(test, people_get(&people_pages[0], "page01") && page_kit_says("_cents\":1234,"));
}

static void t_only_an_owner_is_told_that_changes_wait(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON) && people_new_price());
    CHECK(test, people_get(&people_pages[0], "page01") && page_kit_says("Waiting for the till"));
    CHECK(test, people_get(&people_pages[0], "page02") && page_kit_says("Long drinks"));
    CHECK(test, !page_kit_says("Waiting for the till") && !page_kit_says("b24"));
}

static bool people_led(const may_person *person, const pageaddress_row *row) {
    const may_asking asking = {.person = person, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    return clubd_plan_leads(&asking, row);
}

static bool people_owners_page(const char *name) {
    return strcmp(name, "posts") == 0 || strcmp(name, "post") == 0 || strcmp(name, "money_night") == 0 || strcmp(name, "sold_night") == 0 ||
           strcmp(name, "money") == 0 || strcmp(name, "money_month") == 0 || strcmp(name, "money_gaps") == 0 || strcmp(name, "system") == 0;
}

static void t_no_page_is_for_somebody_who_is_not_active(ctest_t *test) {
    static const may_person active = {.person = 2, .flags = MAY_IS_ACTIVE};
    static const may_person owner = {.person = 1, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    static const may_person former = {.person = 5};
    static const may_person former_owner = {.person = 5, .flags = MAY_IS_OWNER};
    CHECK(test, clubd_plan_fresh(NULL) && clubd_plan_rules.address_count >= 14);
    for (uint32_t index = 0; index < clubd_plan_rules.address_count; index++) {
        const pageaddress_row *row = &clubd_plan_rules.addresses[index];
        const bool is_owners = people_owners_page(row->name);
        CHECK_EQ_STR(test, people_led(&owner, row) ? row->name : "", row->name);
        CHECK_EQ_STR(test, people_led(&active, row) ? row->name : "", is_owners ? "" : row->name);
        CHECK(test, !people_led(&former, row) && !people_led(&former_owner, row) && !people_led(NULL, row));
    }
}

static bool people_says(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!page_kit_says(words[index])) return false;
    }
    return true;
}

static void t_a_page_has_its_title_and_the_way_back(ctest_t *test) {
    static const char *const product[] = {"\"title\":\"Paper Moon\"", "House gin", "\"_back./bar\""};
    static const char *const article[] = {"\"title\":\"Closing the bar\"", "Wipe the counter.", "\"_back./knowhow\""};
    CHECK(test, people_club(PEOPLE_ON));
    CHECK(test, people_get(&people_pages[4], "page02") && people_says(product, 3));
    CHECK(test, people_get(&people_pages[8], "page02") && people_says(article, 3));
}

static void t_an_owners_article_is_named_only_to_an_owner(ctest_t *test) {
    CHECK(test, people_club(PEOPLE_ON));
    CHECK(test, people_get(&people_pages[9], "page01") && page_kit_says("\"title\":\"The safe\""));
    CHECK(test, people_get(&people_pages[9], "page02") && page_kit_says("\"title\":\"Know-how\"") && !page_kit_says("The safe"));
}

static void t_an_unknown_thing_is_said_in_words(ctest_t *test) {
    static const people_ask unknown[] = {{"/bar/999", 0}, {"/bar/group/999", 0}, {"/bar/abc", 0}, {"/knowhow/7", 0}, {"/knowhow/0", 0}, {"/bar/1/2", 0}};
    static const char *const says[] = {"This product is not on the menu.", "This group is not on the menu.", "There is no such page for you."};
    CHECK(test, people_club(PEOPLE_ON));
    for (uint32_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK(test, people_get(&unknown[index], "page02"));
        CHECK(test, !page_kit_says("Paper Moon") && !page_kit_says("Wipe the counter.") && !page_kit_says("could not be read"));
        CHECK_EQ_STR(test, page_kit_says(says[index < 2 ? index : 2]) ? "" : unknown[index].words, "");
    }
}

CTEST_SUITE("clubd_page_people",
            {"staff_get_no_more_than_from_claude_but_the_tills_price", t_staff_get_no_more_than_from_claude_but_the_tills_price},
            {"an_owner_gets_no_more_than_from_claude_but_the_tills_price", t_an_owner_gets_no_more_than_from_claude_but_the_tills_price},
            {"a_removed_person_gets_nothing_on_either_way", t_a_removed_person_gets_nothing_on_either_way},
            {"an_unknown_person_gets_nothing_until_claude_has_added_them", t_an_unknown_person_gets_nothing_until_claude_has_added_them},
            {"the_viewer_sees_what_an_owner_sees", t_the_viewer_sees_what_an_owner_sees},
            {"staff_cannot_tell_that_a_new_price_waits", t_staff_cannot_tell_that_a_new_price_waits},
            {"only_an_owner_is_told_that_changes_wait", t_only_an_owner_is_told_that_changes_wait},
            {"no_page_is_for_somebody_who_is_not_active", t_no_page_is_for_somebody_who_is_not_active},
            {"a_page_has_its_title_and_the_way_back", t_a_page_has_its_title_and_the_way_back},
            {"an_owners_article_is_named_only_to_an_owner", t_an_owners_article_is_named_only_to_an_owner},
            {"an_unknown_thing_is_said_in_words", t_an_unknown_thing_is_said_in_words})
