#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"

enum { GROUPS_PAGES = 4, GROUPS_WAIT_MS = 60000 };

static const char GROUPS_ON[] = "PAGE_BLOCKS=on\n";
static const char *const groups_pages[GROUPS_PAGES] = {"/look?at=/bar&wide=412&line=38", "/look?at=/bar/group/10&wide=412&line=38",
                                                       "/look?at=/bar/group/20&wide=412&line=38", "/look?at=/bar/101&wide=412&line=38"};
static char groups_kept[GROUPS_PAGES][PAGE_KIT_REPLY_BYTES];

static bool groups_bar(const char *token) {
    return page_kit_get(groups_pages[0], token) == 200;
}

static bool groups_ask(const char *arguments, const char *refuses) {
    till_kit_refuses = refuses;
    return keys_kit_call("caller01", "pos", arguments) && hostsim_run_for(&clubd_kit_sim, GROUPS_WAIT_MS) == HOSTSIM_RUNNING;
}

static bool groups_keep(const char *token) {
    for (uint32_t index = 0; index < GROUPS_PAGES; index++) {
        if (page_kit_get(groups_pages[index], token) != 200) return false;
        memcpy(groups_kept[index], page_kit_reply, sizeof groups_kept[index]);
    }
    return true;
}

static uint32_t groups_changed(const char *token) {
    uint32_t changed = 0;
    for (uint32_t index = 0; index < GROUPS_PAGES; index++) {
        bool same = page_kit_get(groups_pages[index], token) == 200 && strcmp(page_kit_reply, groups_kept[index]) == 0;
        changed += same ? 0 : 1;
    }
    return changed;
}

static bool groups_after_a_restart(const char *token) {
    if (!groups_keep(token) || !clubd_kit_stopped()) return false;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && page_kit_wait() && groups_changed(token) == 0;
}

static bool groups_say(const char *token, const char *const *words, uint32_t count) {
    if (!groups_bar(token)) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (!page_kit_says(words[index])) return false;
    }
    return true;
}

static bool groups_silent(const char *const *words, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (page_kit_says(words[index])) return false;
    }
    return true;
}

static const char GROUPS_ADD[] = "\"action\":\"add_category\",\"name\":\"Ciders\"";
static const char GROUPS_RENAME[] = "\"action\":\"update_category\",\"category\":\"20\",\"name\":\"Ciders\"";
static const char GROUPS_LOOK[] = "\"action\":\"list_categories\"";
static const char GROUPS_PRICE[] = "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":1234";
static const char *const groups_refusal[] = {"\"state\":", "No room for it", "Waiting for the till", "\"kind\":", "\"new_name\":"};

static void t_an_owner_sees_a_new_group_wait(ctest_t *test) {
    static const char *const waits[] = {"### Waiting for the till", "\"kind\":\"new\"", "/bar/group/new-1", "\"waits\":\"new\""};
    static const char *const silent[] = {"\"state\":\"refused\"", "/b24/changes/none\"", "/b24/groups/none\"", "\"kind\":\"change\""};
    CHECK(test, till_kit_club(GROUPS_ON) && groups_say("page01", (const char *const[]){"### The menu"}, 1));
    CHECK(test, groups_silent((const char *const[]){"Nothing now"}, 1));
    CHECK(test, groups_ask(GROUPS_ADD, NULL) && groups_say("page01", waits, 4));
    CHECK(test, groups_silent(silent, 4));
    CHECK(test, groups_after_a_restart("page01"));
}

static void t_an_owner_sees_why_a_new_group_was_refused(ctest_t *test) {
    static const char *const refused[] = {"### Waiting for the till", "\"kind\":\"new\"", "\"state\":\"refused\"", "No room for it"};
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_ADD, "/add-sale-item-group"));
    CHECK(test, groups_say("page01", refused, 4) && !page_kit_says("\"kind\":\"change\""));
    CHECK(test, groups_after_a_restart("page01"));
    CHECK(test, groups_say("page02", (const char *const[]){"Beer"}, 1) && groups_silent(groups_refusal, 5));
    CHECK(test, groups_silent((const char *const[]){"Ciders", "\"waits\":\"new\""}, 2));
}

static void t_a_refused_name_is_told_to_owners_and_never_to_staff(ctest_t *test) {
    static const char *const refused[] = {"### Waiting for the till", "\"new_name\":\"Ciders\"", "\"state\":\"refused\"", "No room for it"};
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_RENAME, "/add-sale-item-group"));
    CHECK(test, groups_say("page01", refused, 4) && !page_kit_says("\"kind\":\"new\""));
    CHECK(test, groups_after_a_restart("page01"));
    CHECK(test, groups_say("page02", (const char *const[]){"Beer"}, 1) && groups_silent(groups_refusal, 5) && !page_kit_says("Ciders"));
}

static void t_staff_have_the_same_pages_when_a_name_was_refused(ctest_t *test) {
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_LOOK, NULL) && groups_keep("page02"));
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_RENAME, "/add-sale-item-group"));
    CHECK_EQ_U64(test, groups_changed("page02"), 0);
}

static void t_staff_get_only_the_note_when_a_name_waits(ctest_t *test) {
    static const char *const note[] = {"Ciders", "\"waits\":\"change\""};
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_LOOK, NULL) && groups_keep("page02"));
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_RENAME, NULL));
    CHECK_EQ_U64(test, groups_changed("page02"), 2);
    CHECK(test, groups_say("page02", note, 2) && groups_silent(groups_refusal, 5));
}

static void t_groups_stand_before_products(ctest_t *test) {
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_PRICE, NULL));
    CHECK(test, groups_ask(GROUPS_ADD, NULL) && groups_bar("page01"));
    CHECK(test, page_kit_says("\"new_name\":\"Ciders\"") && page_kit_says("\"new_price_cents\":1234"));
    CHECK(test, page_kit_says("\"b24__groups\",\"b24__changes\""));
    CHECK(test, page_kit_says("/b24/groups/rows\"") && page_kit_says("/b24/changes/rows\""));
}

static void t_products_alone_stand_without_a_word_on_groups(ctest_t *test) {
    static const char *const silent[] = {"\"to_group\":\"/bar/group/new-", "/b24/changes/none\"", "/b24/groups/none\""};
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_PRICE, NULL));
    CHECK(test, groups_bar("page01") && page_kit_says("### Waiting for the till") && page_kit_says("\"new_price_cents\":1234"));
    CHECK(test, groups_silent(silent, 3));
}

static void t_staff_sees_the_menu_and_no_number(ctest_t *test) {
    static const char *const absent[] = {"Waiting for the till", "change not in the till yet", "changes not in the till yet", "_lead",
                                         "\"juiTone\":\"warning\"", "b24"};
    CHECK(test, till_kit_club(GROUPS_ON) && groups_ask(GROUPS_PRICE, NULL));
    CHECK(test, groups_bar("page02") && page_kit_says("The menu") && page_kit_says("Long drinks"));
    CHECK(test, groups_silent(absent, 6));
}

CTEST_SUITE("clubd_page_groups", {"an_owner_sees_a_new_group_wait", t_an_owner_sees_a_new_group_wait},
            {"an_owner_sees_why_a_new_group_was_refused", t_an_owner_sees_why_a_new_group_was_refused},
            {"a_refused_name_is_told_to_owners_and_never_to_staff", t_a_refused_name_is_told_to_owners_and_never_to_staff},
            {"staff_have_the_same_pages_when_a_name_was_refused", t_staff_have_the_same_pages_when_a_name_was_refused},
            {"staff_get_only_the_note_when_a_name_waits", t_staff_get_only_the_note_when_a_name_waits},
            {"groups_stand_before_products", t_groups_stand_before_products},
            {"products_alone_stand_without_a_word_on_groups", t_products_alone_stand_without_a_word_on_groups},
            {"staff_sees_the_menu_and_no_number", t_staff_sees_the_menu_and_no_number})
