#include <stdio.h>
#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_know_stage.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "apps/club/face/reach/face_viewer.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_needs.h"

enum { TONIGHT_NOW_OFFSET_S = 20 * 60, TONIGHT_FORTY = 40, TONIGHT_FORTY_ONE = 41 };

static const char tonight_three_articles[] = "\"articles_count\":3,\"articles_more\":false";

static knowhow_book tonight_extra_book;
static knowhow_text tonight_extra_text;
static knowhow_receipts tonight_extra_receipts;
static house_roles_book tonight_extra_roles;

static face_day_kit *tonight_page_begin(void) {
    face_day_kit *kit = face_day_kit_begin("tonight");
    face_day_kit_block(kit, "waits");
    face_day_kit_block(kit, "next_shift");
    kit->night = core_str_from_cstr("2027-01-16");
    kit->ask.now_utc = face_day_stage_utc("2027-01-16", 19) + TONIGHT_NOW_OFFSET_S;
    kit->asking.now_s = kit->ask.now_utc;
    (void)face_know_stage_begin(kit->stage, INVENTED_SHORT);
    return kit;
}

static void tonight_set_unread_count(face_day_kit *kit, uint32_t count) {
    const knowhow_keep_article *base_art = &kit->stage->articles->articles[0];
    const knowhow_text_entry *base_ent = &kit->stage->article_text->entries[0];
    memset(&tonight_extra_book, 0, sizeof tonight_extra_book);
    memset(&tonight_extra_text, 0, sizeof tonight_extra_text);
    memset(&tonight_extra_receipts, 0, sizeof tonight_extra_receipts);
    tonight_extra_text.used = base_ent->bytes;
    memcpy(tonight_extra_text.pool, kit->stage->article_text->pool + base_ent->start, base_ent->bytes);
    for (uint32_t index = 0u; index < count; index++) {
        tonight_extra_book.articles[index] = *base_art;
        tonight_extra_book.articles[index].article = 200u + index;
        tonight_extra_book.articles[index].marks.everyone = 1u;
        tonight_extra_book.articles[index].marks.archived = 0u;
        tonight_extra_text.entries[index] = *base_ent;
        tonight_extra_text.entries[index].article = 200u + index;
        tonight_extra_text.entries[index].start = 0u;
    }
    tonight_extra_book.count = count;
    tonight_extra_text.count = count;
    kit->stage->articles = &tonight_extra_book;
    kit->stage->article_text = &tonight_extra_text;
    kit->stage->receipts = &tonight_extra_receipts;
}

static void tonight_put_event_day(face_day_kit *kit, uint32_t event, const char *day, const char *name) {
    face_day_stage_move(event, day, 21, 6);
    face_day_stage_call(event, core_str_from_cstr(name));
    kit->stage->calendar.events[event].core.start_utc += 30 * 60;
    kit->stage->calendar.events[event].core.end_utc += 30 * 60;
    kit->stage->roster.event[event].start_utc = kit->stage->calendar.events[event].core.start_utc;
    kit->stage->roster.event[event].end_utc = kit->stage->calendar.events[event].core.end_utc;
}

static void tonight_check_all_known(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    face_day_stage_texts(STAGE_TOMORROW, &face_day_stage_plain);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"line_up\":\"Aster and Birch\""));
    CHECK(test, face_day_kit_says("\"name\":\"Early entry\"") && face_day_kit_says("\"price_cents\":1500"));
    CHECK(test, face_day_kit_says("\"dress\":\"black\""));
    CHECK(test, face_day_kit_says("\"about\":\"Slow music until late, two bars open.\""));
}

static void tonight_check_tickets_only(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    face_day_texts tickets_only = {.line_up = "", .about = "", .dress = "", .ticket = "Door"};
    face_day_stage_texts(STAGE_TOMORROW, &tickets_only);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"line_up\":null") && face_day_kit_says("\"dress\":null"));
    CHECK(test, face_day_kit_says("\"about\":null") && face_day_kit_says("\"name\":\"Door\""));
}

static void t_only_known_facts_are_rows(ctest_t *test) {
    face_day_kit *kit;
    tonight_check_all_known(test);
    tonight_check_tickets_only(test);
    kit = tonight_page_begin();
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"line_up\":null") && face_day_kit_says("\"tickets\":[]") && !face_day_kit_says("\"Divider\""));
    CHECK(test, !face_day_kit_says("Not in the calendar") && !face_day_kit_says("Not said"));
}

static void t_two_kinds_of_tickets_are_two_rows(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    face_day_texts tickets = {.line_up = "", .about = "", .dress = "", .ticket = "Free"};
    face_day_stage_texts(STAGE_TOMORROW, &tickets);
    kit->stage->content.entries[0].tickets[0].price = 0;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"name\":\"Free\"") + face_day_kit_count("\"price_cents\":0"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("\"name\":\"Couple\"") + face_day_kit_count("\"price_cents\":3000"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("\"for_two\":true"), 1);
}

static void t_three_articles_wait_under_the_event(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    tonight_set_unread_count(kit, 3u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(tonight_three_articles) && face_day_kit_says("\"to_articles\":\"/knowhow\""));
    CHECK(test, face_day_kit_says("\"juiTone\":\"warning\""));
    CHECK(test, strstr(face_day_kit_lines(), "Velvet Hour") < strstr(face_day_kit_lines(), tonight_three_articles));
}

static void t_one_article(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    tonight_set_unread_count(kit, 1u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"articles_count\":1,\"articles_more\":false") && face_day_kit_says("\"to_articles\":\"/knowhow\""));
}

static void t_nothing_waits_is_no_card(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    tonight_set_unread_count(kit, 0u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"waits\":{\"rows\":[]") && !face_day_kit_says("Nothing waits"));
    CHECK(test, !face_day_kit_says("\"articles_count\":") && !face_day_kit_says("\"posts_count\":"));
}

static void t_forty_and_more(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    tonight_set_unread_count(kit, TONIGHT_FORTY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"articles_count\":40,\"articles_more\":false"));
    kit = tonight_page_begin();
    tonight_set_unread_count(kit, TONIGHT_FORTY_ONE);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"articles_count\":40,\"articles_more\":true"));
}

static void tonight_check_next_states(ctest_t *test, face_day_kit *kit) {
    face_day_stage_cancel(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"event_title\":\"Paper Lanterns\"") && face_day_kit_says("\"state\":\"cancelled\""));
    memset(&kit->stage->roster.event[STAGE_IN_A_WEEK], 0, sizeof kit->stage->roster.event[STAGE_IN_A_WEEK]);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, !face_day_kit_says("Paper Lanterns"));
    CHECK(test, face_day_kit_says("\"b3\":{\"_state\":[],\"_title\":\"### Your next shift\",\"_seen\":[]"));
}

static void t_the_next_shift_is_the_one_after_tonight(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    face_day_stage_remove(STAGE_TOMORROW_LATE);
    tonight_put_event_day(kit, STAGE_TOMORROW, "2027-01-16", "Velvet Saturday");
    tonight_put_event_day(kit, STAGE_IN_A_WEEK, "2027-01-21", "Paper Lanterns");
    kit->stage->roster.event[STAGE_IN_A_WEEK].row[0].position = STAGE_DOOR;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"night_day\":\"2027-01-21\"") && face_day_kit_says("\"position_name\":\"Door\""));
    CHECK(test, face_day_kit_says("\"event_title\":\"Paper Lanterns\"") && face_day_kit_says("\"/night/2027-01-21\""));
    tonight_check_next_states(test, kit);
}

static void t_a_quiet_monday_is_one_card(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    kit->night = core_str_from_cstr("2027-01-18");
    kit->ask.now_utc = face_day_stage_utc("2027-01-18", 19) + TONIGHT_NOW_OFFSET_S;
    kit->asking.now_s = kit->ask.now_utc;
    tonight_set_unread_count(kit, 0u);
    memset(&kit->stage->roster.event[STAGE_IN_A_WEEK], 0, sizeof kit->stage->roster.event[STAGE_IN_A_WEEK]);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"_seen\":[]"), 2);
    CHECK(test, face_day_kit_says("\"b2\":{\"_state\":[],\"_seen\":[]"));
    CHECK(test, face_day_kit_says("\"b3\":{\"_state\":[],\"_title\":\"### Your next shift\",\"_seen\":[]"));
    CHECK(test, face_day_kit_says("Glass Harbour") && face_day_kit_says("\"what\":\"next\""));
}

static void tonight_check_without(ctest_t *test, face_day_kit *kit, const char *missing, const char *first) {
    kit->stage->without = missing;
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says(first));
}

static void t_a_failed_read_is_said(ctest_t *test) {
    face_day_kit *kit = tonight_page_begin();
    tonight_set_unread_count(kit, 3u);
    tonight_check_without(test, kit, "venue.calendar", "The events of this night could not be read just now.");
    CHECK(test, face_day_kit_says(tonight_three_articles) && face_day_kit_says("Your shifts could not be read just now."));
    tonight_check_without(test, kit, "knowhow.book", "What waits for you could not be read just now.");
    CHECK(test, face_day_kit_says("Velvet Hour") && face_day_kit_says("Glass Harbour"));
    tonight_check_without(test, kit, "staff.roster", "\"why\":\"shifts_unread\"");
    CHECK(test, face_day_kit_says("Your shifts could not be read just now."));
    CHECK(test, face_day_kit_says("Velvet Hour") && face_day_kit_says(tonight_three_articles));
}

static void tonight_check_role(ctest_t *test, uint32_t wide, const may_person *person, bool sees_shift) {
    face_day_kit *kit = tonight_page_begin();
    kit->ask.wide = wide;
    kit->person = *person;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("Velvet Hour"));
    CHECK(test, face_day_kit_says("\"event_title\":\"Glass Harbour\"") == sees_shift);
    CHECK(test, !face_day_kit_says("90125"));
}

static void t_roles_at_both_widths(ctest_t *test) {
    static const uint32_t widths[2] = {390u, 1200u};
    static const may_person owner = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    static const may_person staff_shift = {.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE};
    static const may_person staff_none = {.person = STAGE_BORIS + 1, .flags = MAY_IS_ACTIVE};
    for (uint32_t index = 0u; index < 2u; index++) {
        tonight_check_role(test, widths[index], &owner, true);
        tonight_check_role(test, widths[index], &staff_shift, true);
        tonight_check_role(test, widths[index], &staff_none, false);
    }
}

static const char tonight_partly_read[] = "Some of this could not be read just now.";

static face_day_kit *tonight_posts_begin(uint8_t role, bool owner, uint32_t articles, uint32_t posts) {
    face_day_kit *kit = tonight_page_begin();
    house_roles_person *entry = &tonight_extra_roles.people[POSTS_STAGE_OWNER - 1u];
    tonight_extra_roles = *kit->stage->roles;
    *entry = (house_roles_person){.number = POSTS_STAGE_OWNER, .active = 1u,
                                  .held = HOUSE_ROLES_HAS_NAME | HOUSE_ROLES_HAS_EMAIL | HOUSE_ROLES_HAS_ACTIVE};
    kit->stage->roles = &tonight_extra_roles;
    kit->has_posts = true;
    kit->person = (may_person){.person = POSTS_STAGE_OWNER, .flags = MAY_IS_ACTIVE | (owner ? MAY_IS_OWNER : 0u)};
    tonight_set_unread_count(kit, articles);
    (void)face_posts_stage_begin(role);
    memset(posting_view_bench_posts(), 0, sizeof(posts_state));
    memset(posting_view_bench_pubs(), 0, sizeof(publications_book));
    for (uint32_t number = 1u; number <= posts; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, POSTING_VIEW_WAIT_KIT_DAY + (int64_t)number * 60);
    }
    kit->ask.now_utc = POSTING_VIEW_WAIT_KIT_NOW;
    kit->asking.now_s = kit->ask.now_utc;
    return kit;
}

static void t_two_posts_and_three_articles_are_two_rows(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, 2u);
    const char *posts_at;
    const char *articles_at;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"posts_count\":2") && face_day_kit_says("\"to_posts\":\"/posts\""));
    CHECK(test, face_day_kit_says(tonight_three_articles) && face_day_kit_says("\"to_articles\":\"/knowhow\""));
    posts_at = strstr(face_day_kit_lines(), "\"id\":\"b2__posts_words\"");
    articles_at = strstr(face_day_kit_lines(), "\"id\":\"b2__articles_words\"");
    CHECK(test, posts_at != NULL && articles_at != NULL && posts_at < articles_at);
}

static void t_one_post(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, 1u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"posts_count\":1") && face_day_kit_says("\"to_posts\":\"/posts\""));
}

static void t_only_posts(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 0u, 2u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("\"posts_count\":2") && face_day_kit_says("\"to_posts\":\"/posts\""));
    CHECK(test, face_day_kit_says("\"articles_count\":0") && face_day_kit_says("\"to_articles\":null"));
}

static void t_only_articles(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, 0u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(tonight_three_articles) && face_day_kit_says("\"posts_count\":0"));
    CHECK(test, !face_day_kit_says("\"to_posts\":\"/posts\""));
}

static char tonight_saved_lines[PAGEBLOCKS_LINES_BYTES];

static void tonight_check_no_trace(ctest_t *test, uint8_t role, bool owner) {
    face_day_kit *kit = tonight_posts_begin(role, owner, 3u, 0u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    memcpy(tonight_saved_lines, face_day_kit_lines(), sizeof tonight_saved_lines);
    kit = tonight_posts_begin(role, owner, 3u, 2u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_STR(test, face_day_kit_lines(), tonight_saved_lines);
    CHECK(test, !face_day_kit_says("\"posts_count\":2") && !face_day_kit_says("\"to_posts\":\"/posts\""));
}

static bool tonight_without_approver(uint32_t posts) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, posts);
    face_posts_stage_no_approver();
    return face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_who_may_not_say_yes_sees_no_trace(ctest_t *test) {
    CHECK(test, tonight_without_approver(0u));
    memcpy(tonight_saved_lines, face_day_kit_lines(), sizeof tonight_saved_lines);
    CHECK(test, tonight_without_approver(2u));
    CHECK_EQ_STR(test, face_day_kit_lines(), tonight_saved_lines);
}

static void tonight_owns_articles(void) {
    house_roles_person *owner = &tonight_extra_roles.people[POSTS_STAGE_OWNER - 1u];
    memcpy(owner->email, tonight_extra_roles.owners[0], tonight_extra_roles.owner_bytes[0]);
    owner->email_bytes = tonight_extra_roles.owner_bytes[0];
}

static bool tonight_with_articles(bool owner, uint32_t closed) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_NONE, owner, 3u + closed, 0u);
    if (owner) tonight_owns_articles();
    for (uint32_t index = 3u; index < 3u + closed; index++) tonight_extra_book.articles[index].access = KNOWHOW_ACCESS_OWNERS;
    return face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_staff_cannot_tell_that_an_article_of_the_owners_waits(ctest_t *test) {
    CHECK(test, tonight_with_articles(true, 2u) && face_day_kit_says("\"articles_count\":5"));
    CHECK(test, tonight_with_articles(false, 0u) && face_day_kit_says(tonight_three_articles));
    memcpy(tonight_saved_lines, face_day_kit_lines(), sizeof tonight_saved_lines);
    CHECK(test, tonight_with_articles(false, 2u));
    CHECK_EQ_STR(test, face_day_kit_lines(), tonight_saved_lines);
    CHECK(test, tonight_with_articles(false, TONIGHT_FORTY));
    CHECK_EQ_STR(test, face_day_kit_lines(), tonight_saved_lines);
}

static void t_who_may_not_see_posts_sees_no_trace(ctest_t *test) {
    tonight_check_no_trace(test, POSTING_ROLE_READER, false);
    tonight_check_no_trace(test, POSTING_ROLE_NONE, true);
}

static void t_the_look_only_login(ctest_t *test) {
    bool listed = false;
    for (size_t index = 0u; index < front_needs.viewer_count; index++) {
        if (strcmp(front_needs.viewer[index], "posting.waiting_count") == 0) listed = true;
    }
    CHECK(test, !listed);
    const screenfile_block *waits = face_day_kit_read("waits", SCREENFILE_WIDE);
    CHECK(test, waits != NULL && face_viewer_gets_drawn(&waits->drawn));
}

static void t_a_missing_book_is_said_without_a_number(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, 2u);
    face_posts_stage_without("editorial.posts");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(tonight_three_articles) && face_day_kit_says("\"posts_count\":null"));
    CHECK(test, !face_day_kit_says("\"to_posts\":\"/posts\""));
    CHECK(test, face_day_kit_says(tonight_partly_read));
    face_posts_stage_without(NULL);
}

static void t_a_missing_book_and_nothing_else_is_a_failed_card(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 0u, 2u);
    face_posts_stage_without("editorial.posts");
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says("What waits for you could not be read just now. Load the page again."));
    face_posts_stage_without(NULL);
}

static void t_who_may_not_approve_hears_nothing_of_a_missing_book(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, 2u);
    face_posts_stage_no_approver();
    face_posts_stage_without("editorial.posts");
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(tonight_three_articles) && !face_day_kit_says(tonight_partly_read));
    face_posts_stage_without(NULL);
}

static void t_articles_failed_with_waiting_posts(ctest_t *test) {
    face_day_kit *kit = tonight_posts_begin(POSTING_ROLE_READER, true, 3u, 2u);
    kit->stage->without = "knowhow.book";
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says("\"posts_count\":2") && face_day_kit_says("\"to_posts\":\"/posts\""));
    CHECK(test, face_day_kit_says("Some of this could not be read just now."));
    CHECK(test, !face_day_kit_says(tonight_three_articles));
}

CTEST_SUITE("face_tonight",
            {"only_known_facts_are_rows", t_only_known_facts_are_rows},
            {"two_kinds_of_tickets_are_two_rows", t_two_kinds_of_tickets_are_two_rows},
            {"three_articles_wait_under_the_event", t_three_articles_wait_under_the_event},
            {"one_article", t_one_article},
            {"nothing_waits_is_no_card", t_nothing_waits_is_no_card},
            {"forty_and_more", t_forty_and_more},
            {"the_next_shift_is_the_one_after_tonight", t_the_next_shift_is_the_one_after_tonight},
            {"a_quiet_monday_is_one_card", t_a_quiet_monday_is_one_card},
            {"a_failed_read_is_said", t_a_failed_read_is_said},
            {"roles_at_both_widths", t_roles_at_both_widths},
            {"two_posts_and_three_articles_are_two_rows", t_two_posts_and_three_articles_are_two_rows},
            {"one_post", t_one_post},
            {"who_may_not_say_yes_sees_no_trace", t_who_may_not_say_yes_sees_no_trace},
            {"staff_cannot_tell_that_an_article_of_the_owners_waits", t_staff_cannot_tell_that_an_article_of_the_owners_waits},
            {"only_posts", t_only_posts},
            {"only_articles", t_only_articles},
            {"who_may_not_see_posts_sees_no_trace", t_who_may_not_see_posts_sees_no_trace},
            {"the_look_only_login", t_the_look_only_login},
            {"a_missing_book_is_said_without_a_number", t_a_missing_book_is_said_without_a_number},
            {"a_missing_book_and_nothing_else_is_a_failed_card", t_a_missing_book_and_nothing_else_is_a_failed_card},
            {"who_may_not_approve_hears_nothing_of_a_missing_book", t_who_may_not_approve_hears_nothing_of_a_missing_book},
            {"articles_failed_with_waiting_posts", t_articles_failed_with_waiting_posts})
