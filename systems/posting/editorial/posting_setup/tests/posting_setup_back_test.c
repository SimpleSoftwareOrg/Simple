#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { BACK_CHANNEL = 3, BACK_NOW = 1797000000, BACK_AHEAD = BACK_NOW + 3600 };

static posts_state back_posts;
static rules_state back_rules;
static week_batch_state back_week;
static posting_content_state back_content;
static schedule_state back_schedule;
static char back_text[8192];

static const posting_setup_facts BACK_FROM = {.posts = &back_posts, .rules = &back_rules, .week_batch = &back_week,
                                              .content = &back_content, .schedule = &back_schedule};
static const posting_setup_switch BACK_FACTS = {.from = &BACK_FROM, .now_us = (int64_t)BACK_NOW * 1000000, .channel = BACK_CHANNEL};

static void back_clear(void) {
    memset(&back_posts, 0, sizeof back_posts);
    memset(&back_content, 0, sizeof back_content);
    rules_state_init(&back_rules);
    week_batch_init(&back_week);
    schedule_init(&back_schedule);
}

static void back_plan(ctest_t *test, uint8_t channel, int64_t due_utc) {
    posts_entry *entry = &back_posts.entries[back_posts.count];
    const ev_head approved = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof(editorial_post_approved)};
    const ev_head scheduled = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof(editorial_post_scheduled)};
    editorial_post_approved yes = {.revision = 1u, .person = 7u};
    editorial_post_scheduled plan = {.due_utc = due_utc, .revision = 1u, .channel = channel};
    back_posts.count += 1u;
    memcpy(entry->post_id, &back_posts.count, sizeof back_posts.count);
    entry->channel = channel;
    entry->revision = 1u;
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    memcpy(yes.post_id, entry->post_id, sizeof yes.post_id);
    memcpy(plan.post_id, entry->post_id, sizeof plan.post_id);
    CHECK(test, schedule_fold(&back_schedule, &approved, &yes));
    CHECK(test, schedule_fold(&back_schedule, &scheduled, &plan));
}

static void back_set_place(void) {
    posting_route_ids *place = &back_content.places.channel_route_ids[BACK_CHANNEL - 1];
    *place = (posting_route_ids){.present = 1, .count = 1, .channel = BACK_CHANNEL,
                                 .items = {{.kind = EDITORIAL_ROUTE_ID_CHAT, .len = 1, .value = {'x'}}}};
}

static void back_hold_text(ctest_t *test, uint8_t mode) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {5u};
    posting_content_channel *channel = &back_content.channels[BACK_CHANNEL - 1];
    editorial_post_drafted fact = {.event_start_utc = BACK_AHEAD + 3600, .revision = 1, .text_bytes = 4, .channel = BACK_CHANNEL,
                                   .brand = 1, .lang = {'e', 'n'}};
    memcpy(fact.post_id, back_posts.entries[0].post_id, sizeof fact.post_id);
    memcpy(fact.event_id, event_id, sizeof fact.event_id);
    channel->has_desc = 1;
    channel->mode = mode;
    channel->desc = (editorial_channel_desc){.channel = BACK_CHANNEL, .mode = mode, .service = 1, .enabled = 1};
    CHECK(test, posting_content_kit_event(&back_content, event_id, fact.event_start_utc));
    CHECK(test, posting_content_kit_rule(&back_content, BACK_CHANNEL, "en"));
    CHECK(test, posting_content_kit_post(&back_content, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&back_content, fact.post_id));
}

static const char *back_says(const posting_setup_switch *facts, size_t cap) {
    posting_view_buf buf = {.data = back_text, .cap = cap};
    memset(back_text, 0, sizeof back_text);
    posting_setup_switch_put_going(&buf, facts);
    return back_text;
}

static void t_posting_setup_switch_names_only_what_is_ahead_on_this_channel(ctest_t *test) {
    back_clear();
    back_plan(test, BACK_CHANNEL, BACK_NOW);
    back_plan(test, BACK_CHANNEL + 1u, BACK_AHEAD);
    CHECK_EQ_STR(test, back_says(&BACK_FACTS, sizeof back_text - 1u), "");
    back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    CHECK_EQ_STR(test, back_says(&BACK_FACTS, sizeof back_text - 1u),
                 "These posts go out by themselves once the channel is switched on; if a person already posted one of them there,"
                 " stop it, or it is online twice:\n(written by a person): on 2026-12-11 15:40Z; to stop it call withdraw"
                 " with post_id=03000000000000000000000000000000\n");
}

static const char *back_answers(uint8_t before, uint8_t after, uint8_t is_shut) {
    posting_setup_switch facts = BACK_FACTS;
    posting_view_buf buf = {.data = back_text, .cap = sizeof back_text - 1u};
    facts.said_before = posting_channel_mode_by_setting(0u, before);
    facts.said_after = posting_channel_mode_by_setting(facts.said_before, after);
    facts.is_shut = is_shut;
    memset(back_text, 0, sizeof back_text);
    posting_setup_switch_put_answer(&buf, &facts);
    return back_text;
}

static void t_posting_setup_switch_says_that_publishing_is_off(ctest_t *test) {
    static const char off[] = "Publishing is switched off on this channel now. To switch it on call switch_set: it shows first what goes out.\n";
    back_clear();
    CHECK(test, strstr(back_answers(EDITORIAL_MODE_API, EDITORIAL_MODE_API, 1u), off) != NULL);
    CHECK(test, strstr(back_answers(EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_API, 0u), off) != NULL);
    CHECK(test, strstr(back_answers(EDITORIAL_MODE_API, EDITORIAL_MODE_API, 0u), off) == NULL);
    CHECK(test, strstr(back_answers(EDITORIAL_MODE_API, EDITORIAL_MODE_MANUAL, 1u), off) == NULL);
    CHECK(test, strstr(back_answers(0u, EDITORIAL_MODE_API, 1u), off) == NULL);
}

static const char *back_first(const posting_out_first *first) {
    posting_view_buf buf = {.data = back_text, .cap = sizeof back_text - 1u};
    memset(back_text, 0, sizeof back_text);
    posting_setup_switch_put_first(&buf, &BACK_FACTS, first);
    return back_text;
}

static void t_posting_setup_first_place_names_only_its_own_posts(ctest_t *test) {
    static const char line[] = "These posts waited for a destination and go out there by themselves:\n";
    const posting_out_first of_channel = {.channel = BACK_CHANNEL, .has_place = 1u};
    const posting_out_first of_rule = {.route_id = 1u, .channel = BACK_CHANNEL, .has_place = 1u};
    const posting_out_first of_later_rule = {.route_id = 2u, .channel = BACK_CHANNEL, .has_place = 1u};
    const posting_out_first of_other = {.channel = BACK_CHANNEL + 1u, .has_place = 1u};
    const posting_out_first of_address = {.channel = BACK_CHANNEL, .has_address = 1u};
    back_clear();
    back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    back_hold_text(test, EDITORIAL_MODE_API);
    CHECK(test, strstr(back_first(&of_channel), line) == back_text && strstr(back_text, "with post_id=01000000") != NULL);
    CHECK(test, strstr(back_first(&of_rule), line) == back_text);
    CHECK_EQ_STR(test, back_first(&of_later_rule), "");
    CHECK_EQ_STR(test, back_first(&of_other), "");
    CHECK_EQ_STR(test, back_first(&of_address), "");
}

static void t_posting_setup_switch_counts_what_has_no_room(ctest_t *test) {
    back_clear();
    for (uint32_t round = 0; round < 3u; round++) back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    CHECK(test, strstr(back_says(&BACK_FACTS, 2u * POSTING_SETUP_SWITCH_ROOM), "\nand 2 more; waiting does not list a planned post:"
          " call where with the event_id of its event, or show with its post_id\n") != NULL);
}

static void t_posting_setup_switch_a_post_without_a_destination_goes_once_one_is_set(ctest_t *test) {
    for (uint8_t mode = EDITORIAL_MODE_API; mode <= EDITORIAL_MODE_DESK; mode++) {
        back_clear();
        back_plan(test, BACK_CHANNEL, BACK_AHEAD);
        back_hold_text(test, mode);
        CHECK_EQ_STR(test, back_says(&BACK_FACTS, sizeof back_text - 1u),
                     "These posts have no destination and go out by themselves once one is set (alerts names the call) and the channel is switched on;"
                     " if a person already posted one of them there, stop it, or it is online twice:\n"
                     "(written by a person): on 2026-12-11 15:40Z; to stop it call withdraw with post_id=01000000000000000000000000000000\n");
        CHECK(test, strstr(back_says(&BACK_FACTS, POSTING_SETUP_SWITCH_ROOM), "and 1 more; alerts names them\n") != NULL);
        back_set_place();
        CHECK(test, strstr(back_says(&BACK_FACTS, sizeof back_text - 1u), "These posts go out by themselves once the channel is switched on") != NULL);
        CHECK(test, strstr(back_text, "no destination") == NULL);
    }
}

static void t_posting_setup_switch_a_day_made_quiet_later_is_named(ctest_t *test) {
    const editorial_rule_quiet_date date = {.local_day = rules_local_day(&back_rules.zone, BACK_AHEAD)};
    const ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = sizeof date, .seq = 9u};
    back_clear();
    back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    back_plan(test, BACK_CHANNEL, BACK_AHEAD + 86400);
    CHECK(test, strstr(back_says(&BACK_FACTS, sizeof back_text - 1u), "quiet") == NULL);
    CHECK(test, rules_fold(&back_rules, &head, &date));
    CHECK(test, strstr(back_says(&BACK_FACTS, sizeof back_text - 1u),
                       ": on 2026-12-11 15:40Z, held while its day is quiet; to stop it call withdraw with post_id=01") != NULL);
    CHECK(test, strstr(back_text, ": on 2026-12-12 15:40Z; to stop it call withdraw with post_id=02") != NULL);
}

CTEST_SUITE("posting_setup_switch",
            {"names_only_what_is_ahead_on_this_channel", t_posting_setup_switch_names_only_what_is_ahead_on_this_channel},
            {"a_post_without_a_destination_goes_once_one_is_set", t_posting_setup_switch_a_post_without_a_destination_goes_once_one_is_set},
            {"a_day_made_quiet_later_is_named", t_posting_setup_switch_a_day_made_quiet_later_is_named},
            {"says_that_publishing_is_off", t_posting_setup_switch_says_that_publishing_is_off},
            {"first_place_names_only_its_own_posts", t_posting_setup_first_place_names_only_its_own_posts},
            {"counts_what_has_no_room", t_posting_setup_switch_counts_what_has_no_room})
