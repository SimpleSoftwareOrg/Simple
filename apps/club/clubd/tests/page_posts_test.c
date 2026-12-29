#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum { PAGE_POSTS_PEOPLE = 5, PAGE_POSTS_ADDRESSES = 6, PAGE_POSTS_LINES = 1024, PAGE_POSTS_LINK = 64, PAGE_POSTS_NEVER = 8 };

static const char page_posts_role[] = "You may not read the posts yet.";
static const char page_posts_missing[] = "There is no such page for you.";
static const char *const page_posts_never[PAGE_POSTS_NEVER] = {"1009998887776", "998887776", "zz-invented", "content_hash", "caller01@", "Bearer",
                                                                "images.example", "1000000001"};
static char page_posts_lines[PAGE_POSTS_LINES];
static char page_posts_kept[PAGE_KIT_REPLY_BYTES];

static bool page_posts_open(const char *more) {
    int written = snprintf(page_posts_lines, sizeof page_posts_lines, "PAGE_BLOCKS=on\n%s%s", keys_kit_lines, more);
    return written > 0 && (size_t)written < sizeof page_posts_lines && posts_kit_club(page_posts_lines);
}

static const char *page_posts_link(posts_kit_which which) {
    static char link[PAGE_POSTS_LINK];
    (void)snprintf(link, sizeof link, "/posts/%s", posts_kit_numbers[which]);
    return link;
}

static const char *page_posts_told(void) {
    for (uint32_t index = 0; index < PAGE_POSTS_NEVER; index++) {
        if (page_kit_says(page_posts_never[index])) return page_posts_never[index];
    }
    return "";
}

static const char *page_posts_text(void) {
    for (uint32_t which = 0; which < POSTS_KIT_POSTS; which++) {
        if (page_kit_says(posts_kit_texts[which])) return posts_kit_texts[which];
    }
    return "";
}

static const char *page_posts_lacks(const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!page_kit_says(words[index])) return words[index];
    }
    return "";
}

static void t_an_owner_with_a_role_sees_the_three_lists(ctest_t *test) {
    static const char *const words[] = {"\"title\":\"Posts\"", "Not sent"};
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_STR(test, page_posts_lacks(words, sizeof words / sizeof words[0]), "");
    for (uint32_t which = POSTS_KIT_WAITING; which <= POSTS_KIT_NOT_SENT; which++) CHECK(test, page_kit_says(page_posts_link(which)));
    CHECK(test, !page_kit_says(page_posts_role));
    CHECK_EQ_STR(test, page_posts_told(), "");
    CHECK(test, posts_kit_look_at(POSTS_KIT_NOT_SENT, "page01") && page_kit_says("A person reported that it was not posted"));
}

static const char *const page_posts_titles[POSTS_KIT_POSTS] = {"\"title\":\"Quiz night: bring", "\"title\":\"Vinyl evening: the", "\"title\":\"Open stage: ten",
                                                              "\"title\":\"Film night: the", "\"title\":\"Garden breakfast"};

static void t_each_post_has_its_page_and_the_way_back(ctest_t *test) {
    static const char *const says[POSTS_KIT_POSTS] = {"\"step\":\"approve\"", "\"leaves\":\"goes\"", "\"state\":\"not_sent\"",
                                                         "\"unsaid\":\"refused\"", "\xf0\x9f\x8c\xb8"};
    CHECK(test, page_posts_open(""));
    for (uint32_t which = 0; which < POSTS_KIT_POSTS; which++) {
        CHECK(test, posts_kit_look_at(which, "page01"));
        CHECK_EQ_STR(test, page_kit_says(says[which]) ? "" : says[which], "");
        CHECK(test, page_kit_says("\"_back./posts\"") && !page_kit_says("\"title\":\"Post\""));
        CHECK_EQ_STR(test, page_kit_says(page_posts_titles[which]) ? "" : page_posts_titles[which], "");
        CHECK_EQ_STR(test, page_posts_told(), "");
    }
}

static void page_posts_check_none(ctest_t *test, const char *const *words, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, !page_kit_says(words[index]));
}

static void t_a_list_of_unsent_posts_without_a_post_is_not_spoken_of(ctest_t *test) {
    static const char *const silent[] = {"Nothing now"};
    int written = snprintf(page_posts_lines, sizeof page_posts_lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    CHECK(test, written > 0 && (size_t)written < sizeof page_posts_lines);
    CHECK(test, page_kit_start(page_posts_lines) && page_kit_club() && keys_kit_channel_ready());
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK(test, page_kit_says("Needs a yes"));
    page_posts_check_none(test, silent, 1);
}

static void t_an_unknown_number_is_no_post(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look("/posts/ffffffffffffffffffffffffffffffff", "page01"));
    CHECK(test, page_kit_says("This post is not here.") && page_kit_says("\"title\":\"Post\""));
    CHECK(test, posts_kit_look("/posts/12", "page01") && page_kit_says(page_posts_missing));
}

static const char *page_posts_address(uint32_t index) {
    return index < POSTS_KIT_POSTS ? page_posts_link(index) : "/posts";
}

static void page_posts_put(char *text, const char *from, const char *into) {
    for (char *place = strstr(text, from); place != NULL; place = strstr(place, from)) memcpy(place, into, strlen(into));
}

static void page_posts_without_the_minute(char *text) {
    static const char now[] = "\"now\":\"";
    char *place = strstr(text, now);
    for (place = place == NULL ? text + strlen(text) : place + sizeof now - 1u; *place != '\0' && *place != '"'; place++) *place = '0';
}

static bool page_posts_like_a_missing_one(const char *address, const char *token) {
    static char invented[PAGE_POSTS_LINK];
    (void)snprintf(invented, sizeof invented, "%s", address);
    page_posts_put(invented, "posts", "pasta");
    if (!posts_kit_look(invented, token)) return false;
    page_posts_without_the_minute(page_kit_reply);
    memcpy(page_posts_kept, page_kit_reply, sizeof page_posts_kept);
    if (!posts_kit_look(address, token)) return false;
    page_posts_put(page_kit_reply, "posts", "pasta");
    page_posts_without_the_minute(page_kit_reply);
    return strcmp(page_kit_reply, page_posts_kept) == 0;
}

static void page_posts_check_closed(ctest_t *test, const char *token) {
    for (uint32_t index = 0; index < PAGE_POSTS_ADDRESSES; index++) CHECK(test, page_posts_like_a_missing_one(page_posts_address(index), token));
    CHECK(test, posts_kit_look("/menu", token) && !page_kit_says("_go./posts"));
}

static void t_nobody_else_learns_that_the_page_is_there(ctest_t *test) {
    static const char *const people[PAGE_POSTS_PEOPLE] = {"page02", "page03", "page04", "page05", "page06"};
    CHECK(test, page_posts_open(""));
    for (uint32_t person = 0; person < PAGE_POSTS_PEOPLE; person++) page_posts_check_closed(test, people[person]);
    CHECK(test, posts_kit_look("/posts", "page02") && page_kit_says(page_posts_missing));
    CHECK(test, !page_posts_like_a_missing_one("/posts", "page01"));
}

static void t_staff_with_a_posting_role_learn_nothing_either(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_call("\"action\":\"editors_set\",\"person\":2,\"role\":2"));
    CHECK(test, posts_kit_call("\"action\":\"approvers_set\",\"person\":2,\"enabled\":true"));
    page_posts_check_closed(test, "page02");
    CHECK(test, posts_kit_look("/posts", "page02") && page_kit_says(page_posts_missing));
    CHECK(test, posts_kit_look("/posts", "page01") && page_kit_says("Quiz night"));
}

static void t_the_viewer_reads_the_posts_and_no_name(ctest_t *test) {
    CHECK(test, page_posts_open("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"));
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK(test, posts_kit_look("/posts", "service_reader") && page_kit_says(page_posts_link(POSTS_KIT_WAITING)));
    CHECK_EQ_STR(test, page_posts_told(), "");
    CHECK(test, posts_kit_look(page_posts_link(POSTS_KIT_WAITING), "service_reader") && page_kit_says(posts_kit_texts[POSTS_KIT_WAITING]));
    CHECK(test, posts_kit_fact("lacks", "look_only") && !posts_kit_fact("lacks", "approver"));
    CHECK_EQ_STR(test, page_posts_told(), "");
    CHECK(test, posts_kit_look("/menu", "service_reader") && page_kit_says("_go./posts"));
}

static bool page_posts_shut(const char *address, const char *token) {
    if (!posts_kit_look(address, token) || posts_kit_fact("state", "") || posts_kit_fact("step", "")) return false;
    return page_kit_says(page_posts_role) && page_posts_text()[0] == '\0' && page_posts_told()[0] == '\0';
}

static bool page_posts_closed(const char *address) {
    return page_posts_shut(address, "page01");
}

static bool page_posts_sends_a_row(const char *address) {
    const char *data = posts_kit_look(address, "page01") ? strstr(page_kit_reply, "\"dataModel\":{") : NULL;
    return data == NULL || strstr(data, "\"rows\":[{") != NULL || strstr(data, "\"to_post\":") != NULL;
}

static uint32_t page_posts_rows_sent(void) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PAGE_POSTS_ADDRESSES; index++) count += page_posts_sends_a_row(page_posts_address(index)) ? 1u : 0u;
    return count;
}

static void t_an_owner_without_the_role_reads_nothing(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK_EQ_U64(test, page_posts_rows_sent(), PAGE_POSTS_ADDRESSES);
    CHECK(test, posts_kit_role("0"));
    CHECK_EQ_U64(test, page_posts_rows_sent(), 0);
    for (uint32_t index = 0; index < PAGE_POSTS_ADDRESSES; index++) CHECK(test, page_posts_closed(page_posts_address(index)));
    CHECK(test, posts_kit_look("/menu", "page01") && page_kit_says("_go./posts"));
}

static bool page_posts_same_as_unknown(posts_kit_which which) {
    static const char unknown[] = "ffffffffffffffffffffffffffffffff";
    char number[sizeof unknown];
    (void)snprintf(number, sizeof number, "%s", posts_kit_numbers[which]);
    if (!posts_kit_look("/posts/ffffffffffffffffffffffffffffffff", "page01")) return false;
    page_posts_without_the_minute(page_kit_reply);
    memcpy(page_posts_kept, page_kit_reply, sizeof page_posts_kept);
    if (!posts_kit_look_at(which, "page01")) return false;
    page_posts_without_the_minute(page_kit_reply);
    page_posts_put(page_kit_reply, number, unknown);
    return strcmp(page_kit_reply, page_posts_kept) == 0;
}

static void t_an_owner_without_the_role_cannot_tell_a_post_from_none(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    for (uint32_t which = 0; which < POSTS_KIT_POSTS; which++) CHECK(test, !page_posts_same_as_unknown(which));
    CHECK(test, posts_kit_role("0"));
    for (uint32_t which = 0; which < POSTS_KIT_POSTS; which++) CHECK(test, page_posts_same_as_unknown(which));
}

static void page_posts_check_shut_again(ctest_t *test) {
    CHECK(test, posts_kit_role("0") && page_posts_closed("/posts"));
    CHECK(test, !page_kit_says(page_posts_link(POSTS_KIT_WAITING)));
}

static void t_the_role_opens_and_closes_the_page_at_once(ctest_t *test) {
    CHECK(test, page_posts_open("") && posts_kit_role("0") && page_posts_closed("/posts"));
    CHECK(test, posts_kit_role("1") && !page_posts_closed("/posts"));
    CHECK(test, !page_kit_says(page_posts_role) && page_kit_says(page_posts_link(POSTS_KIT_WAITING)));
    page_posts_check_shut_again(test);
}

static bool page_posts_owners(const char *owners) {
    static char lines[2 * PAGE_POSTS_LINES];
    const int written = snprintf(lines, sizeof lines, "%s%s", page_kit_lines, page_posts_lines);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof lines && keys_kit_credentials(owners, lines) && keys_kit_restart();
}

static bool page_posts_second_owner(void) {
    if (!page_posts_open("") || !page_posts_owners("caller01@example.org,caller04@example.org")) return false;
    return keys_kit_call("caller01", "posting", "\"action\":\"editors_set\",\"person\":4,\"role\":1");
}

static void page_posts_check_second_reads(ctest_t *test) {
    CHECK(test, posts_kit_look("/posts", "page04") && page_kit_says(page_posts_link(POSTS_KIT_NOT_SENT)) && page_kit_says(page_posts_link(POSTS_KIT_WAITING)));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page04") && page_kit_says(posts_kit_texts[POSTS_KIT_WAITING]));
    CHECK(test, posts_kit_look("/menu", "page04") && page_kit_says("_go./posts"));
}

static void t_an_owner_who_was_removed_finds_no_page(ctest_t *test) {
    CHECK(test, page_posts_second_owner());
    page_posts_check_second_reads(test);
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":4"));
    page_posts_check_closed(test, "page04");
    CHECK(test, posts_kit_look("/posts", "page01") && page_kit_says(page_posts_link(POSTS_KIT_NOT_SENT)));
}

static void t_who_is_no_owner_any_more_finds_no_page_with_the_role(ctest_t *test) {
    CHECK(test, page_posts_second_owner());
    page_posts_check_second_reads(test);
    CHECK(test, page_posts_owners(keys_kit_owner));
    page_posts_check_closed(test, "page04");
    CHECK(test, posts_kit_look("/posts", "page01") && page_kit_says(page_posts_link(POSTS_KIT_NOT_SENT)));
}

static void t_the_role_taken_between_two_looks_closes_a_post(ctest_t *test) {
    CHECK(test, page_posts_second_owner());
    page_posts_check_second_reads(test);
    CHECK(test, keys_kit_call("caller01", "posting", "\"action\":\"editors_set\",\"person\":4,\"role\":0"));
    for (uint32_t index = 0; index < PAGE_POSTS_ADDRESSES; index++) CHECK(test, page_posts_shut(page_posts_address(index), "page04"));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says(posts_kit_texts[POSTS_KIT_WAITING]));
}

static uint32_t page_posts_hits(const char *needle) {
    uint32_t count = 0;
    size_t length = strlen(needle);
    for (const char *place = strstr(page_kit_reply, needle); place != NULL; place = strstr(place + length, needle)) count++;
    return count;
}

static void t_the_reason_stands_once_under_a_post_not_sent(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_U64(test, page_posts_hits("A person reported that it was not posted"), 1u);
}

static void t_the_page_of_a_post_says_who_approved_it(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look_at(POSTS_KIT_PLANNED, "page01"));
    CHECK(test, posts_kit_fact("yes", "counts"));
    CHECK(test, posts_kit_fact("person", "Owner Example\"") && posts_kit_fact("yes_at", "2027-01-15T"));
}

static void t_an_ended_approval_says_why(ctest_t *test) {
    char words[256];
    CHECK(test, page_posts_open(""));
    (void)snprintf(words, sizeof words, "\"action\":\"withdraw\",\"post_id\":\"%s\"", posts_kit_numbers[POSTS_KIT_PLANNED]);
    CHECK(test, posts_kit_call(words));
    CHECK(test, posts_kit_look_at(POSTS_KIT_PLANNED, "page01"));
    CHECK(test, posts_kit_fact("yes", "ended"));
    CHECK(test, posts_kit_fact("why", "taken_back"));
}

static void t_nobody_has_approved_is_said_only_with_a_row(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK_EQ_U64(test, page_posts_hits("\"yes\":\"none\""), 1u);
    CHECK(test, posts_kit_look("/posts/ffffffffffffffffffffffffffffffff", "page01"));
    CHECK(test, page_kit_says("Not known who approved this."));
    CHECK_EQ_U64(test, page_posts_hits("\"yes\":\"none\""), 0u);
}

static bool page_posts_approve_as(const char *token, posts_kit_which which) {
    static char words[PAGE_POSTS_LINES / 4];
    static const char mark[] = "content_hash: ";
    char hash[65];
    int written = snprintf(words, sizeof words, "\"action\":\"show\",\"post_id\":\"%s\"", posts_kit_numbers[which]);
    if (written <= 0 || (size_t)written >= sizeof words || !keys_kit_call(token, "posting", words)) return false;
    const char *found = strstr(keys_kit_reply, mark);
    if (found == NULL || strspn(found + sizeof mark - 1u, "0123456789abcdef") < 64u) return false;
    memcpy(hash, found + sizeof mark - 1u, 64u);
    hash[64] = '\0';
    written = snprintf(words, sizeof words, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"",
                       posts_kit_numbers[which], hash);
    return written > 0 && (size_t)written < sizeof words && keys_kit_call(token, "posting", words);
}

static bool page_posts_person_left(void) {
    if (!page_posts_open("") || !page_posts_owners("caller01@example.org,caller04@example.org")) return false;
    if (!keys_kit_call("caller01", "posting", "\"action\":\"editors_set\",\"person\":4,\"role\":2")) return false;
    if (!keys_kit_call("caller01", "posting", "\"action\":\"approvers_set\",\"person\":4,\"enabled\":true")) return false;
    if (!page_posts_approve_as("caller04", POSTS_KIT_WAITING)) return false;
    return keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":4");
}

static void t_a_person_who_left_has_no_number_on_the_page(ctest_t *test) {
    CHECK(test, page_posts_person_left());
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, page_kit_says("\"person_gone\":true"));
    CHECK(test, !page_kit_says("Coat Example"));
    CHECK(test, !posts_kit_fact("person", "") && !page_kit_says("\"person\":4"));
}

static void t_the_viewer_reads_when_and_no_name(ctest_t *test) {
    CHECK(test, page_posts_open("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"));
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK(test, posts_kit_look_at(POSTS_KIT_PLANNED, "service_reader"));
    CHECK(test, posts_kit_fact("yes", "counts"));
    CHECK(test, posts_kit_fact("yes_at", "2027-01-15T"));
    CHECK(test, !page_kit_says("Owner Example"));
    CHECK(test, !posts_kit_fact("person", "") && !page_kit_says("\"person\":4"));
}

static void t_a_person_without_the_role_sees_the_sentence_and_no_card(ctest_t *test) {
    static const char *const absent[] = {"\"to_post\":", "\"state\":\""};
    CHECK(test, page_posts_open("") && posts_kit_role("0"));
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK(test, page_kit_says(page_posts_role));
    CHECK(test, page_kit_says("\"_lead\":[]"));
    CHECK(test, page_kit_says("\"_boxes\":[]"));
    CHECK(test, page_kit_says("\"_tone\":\"\""));
    CHECK(test, page_kit_says("\"_heads\":[]"));
    page_posts_check_none(test, absent, 2);
}

static void t_every_post_stands_once(ctest_t *test) {
    static const char *const titles[3] = {"Quiz night: bring", "Vinyl evening: the", "Open stage: ten"};
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look("/posts", "page01"));
    for (uint32_t which = POSTS_KIT_WAITING; which <= POSTS_KIT_NOT_SENT; which++) {
        CHECK_EQ_U64(test, page_posts_hits(page_posts_link(which)), 1);
        CHECK_EQ_U64(test, page_posts_hits(titles[which]), 1);
    }
}

static void page_posts_check_no_card(ctest_t *test) {
    const char *none_part = strstr(page_kit_reply, "\"id\":\"b83__l\"");
    const char *card_one = strstr(page_kit_reply, "\"id\":\"b83__a\",\"component\":\"Card\"");
    CHECK(test, page_kit_says("\"rows\":[]"));
    CHECK(test, page_kit_says("\"none\":[{\"text\":"));
    CHECK(test, none_part != NULL && card_one != NULL && none_part < card_one);
    CHECK(test, !page_kit_says("\"children\":[\"b83__l\",\"b83__a\"]"));
    CHECK(test, !page_kit_says("\"children\":[\"b83__a\",\"b83__l\"]"));
    CHECK_EQ_U64(test, page_posts_hits("\"id\":\"b83__a\",\"component\":\"Card\""), 1u);
    CHECK_EQ_U64(test, page_posts_hits("\"id\":\"b83__b\",\"component\":\"Card\""), 1u);
}

static void t_a_stranger_sees_the_sentence_and_no_card(ctest_t *test) {
    CHECK(test, page_posts_open("") && posts_kit_role("0"));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, page_kit_says(page_posts_role));
    CHECK(test, !page_kit_says(posts_kit_texts[POSTS_KIT_WAITING]));
    page_posts_check_no_card(test);
}

static void t_a_post_that_is_not_there_has_no_card(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look("/posts/ffffffffffffffffffffffffffffffff", "page01"));
    CHECK(test, page_kit_says("This post is not here."));
    CHECK(test, page_kit_says("\"title\":\"Post\""));
    page_posts_check_no_card(test);
}

static void t_the_press_stays_where_it_is(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, !page_kit_says("\"_press\""));
    CHECK(test, !page_kit_says("\"Approve\""));
    CHECK(test, posts_kit_fact("step", "approve"));
}

static bool page_posts_all_empty(const char *key) {
    for (const char *place = strstr(page_kit_reply, key); place != NULL; place = strstr(place + 1, key)) {
        const char *value = place + strlen(key);
        if (strncmp(value, "null", 4) != 0 && (value[0] != '0' || strspn(value, "0123456789") != 1)) return false;
    }
    return true;
}

static bool page_posts_tonight_silent(const char *token) {
    if (!posts_kit_look("/", token)) return false;
    if (page_kit_says("Some of this could not be read") || page_kit_says("What waits for you could not be read")) return false;
    return page_posts_all_empty("\"posts_count\":") && page_posts_all_empty("\"to_posts\":");
}

static bool page_posts_tonight_counted(void) {
    if (page_kit_says("\"posts_count\":0") || page_kit_says("\"posts_count\":null")) return false;
    return page_kit_says("\"posts_count\":") && page_kit_says("\"to_posts\":\"/posts\"");
}

static void t_tonight_respects_posts_switch_and_viewer(ctest_t *test) {
    CHECK(test, page_posts_open(""));
    CHECK(test, posts_kit_look("/", "page01"));
    CHECK(test, page_posts_tonight_counted());
    CHECK(test, page_posts_open("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"));
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK(test, page_posts_tonight_silent("service_reader"));
    CHECK(test, page_posts_open("PAGE_OFF=/posts\n"));
    CHECK(test, page_posts_tonight_silent("page01"));
}

CTEST_SUITE("clubd_page_posts", {"an_owner_with_a_role_sees_the_three_lists", t_an_owner_with_a_role_sees_the_three_lists},
            {"each_post_has_its_page_and_the_way_back", t_each_post_has_its_page_and_the_way_back},
            {"nobody_else_learns_that_the_page_is_there", t_nobody_else_learns_that_the_page_is_there},
            {"staff_with_a_posting_role_learn_nothing_either", t_staff_with_a_posting_role_learn_nothing_either},
            {"the_viewer_reads_the_posts_and_no_name", t_the_viewer_reads_the_posts_and_no_name},
            {"a_list_of_unsent_posts_without_a_post_is_not_spoken_of", t_a_list_of_unsent_posts_without_a_post_is_not_spoken_of},
            {"an_unknown_number_is_no_post", t_an_unknown_number_is_no_post},
            {"an_owner_without_the_role_reads_nothing", t_an_owner_without_the_role_reads_nothing},
            {"an_owner_without_the_role_cannot_tell_a_post_from_none", t_an_owner_without_the_role_cannot_tell_a_post_from_none},
            {"the_role_opens_and_closes_the_page_at_once", t_the_role_opens_and_closes_the_page_at_once},
            {"an_owner_who_was_removed_finds_no_page", t_an_owner_who_was_removed_finds_no_page},
            {"who_is_no_owner_any_more_finds_no_page_with_the_role", t_who_is_no_owner_any_more_finds_no_page_with_the_role},
            {"the_role_taken_between_two_looks_closes_a_post", t_the_role_taken_between_two_looks_closes_a_post},
            {"a_person_without_the_role_sees_the_sentence_and_no_card", t_a_person_without_the_role_sees_the_sentence_and_no_card},
            {"the_reason_stands_once_under_a_post_not_sent", t_the_reason_stands_once_under_a_post_not_sent},
            {"the_page_of_a_post_says_who_approved_it", t_the_page_of_a_post_says_who_approved_it},
            {"an_ended_approval_says_why", t_an_ended_approval_says_why},
            {"nobody_has_approved_is_said_only_with_a_row", t_nobody_has_approved_is_said_only_with_a_row},
            {"a_person_who_left_has_no_number_on_the_page", t_a_person_who_left_has_no_number_on_the_page},
            {"the_viewer_reads_when_and_no_name", t_the_viewer_reads_when_and_no_name},
            {"every_post_stands_once", t_every_post_stands_once},
            {"a_stranger_sees_the_sentence_and_no_card", t_a_stranger_sees_the_sentence_and_no_card},
            {"a_post_that_is_not_there_has_no_card", t_a_post_that_is_not_there_has_no_card},
            {"the_press_stays_where_it_is", t_the_press_stays_where_it_is},
            {"tonight_respects_posts_switch_and_viewer", t_tonight_respects_posts_switch_and_viewer})
