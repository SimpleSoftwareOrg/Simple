#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum { NEED_NOW = 1800000000, NEED_DAY = 86400, NEED_CHANNEL = 1, NEED_SHOW = 1, NEED_GROUPS = 14, NEED_MANY = 9 };

static const char need_step[] = "put the picture into the event's page in the calendar; the draft follows by itself, then approve it";
static const char need_why[] = "a picture is missing: this channel needs one, the post has none";
static posting_view_bench need_bench;

static void need_post(uint32_t num, uint8_t state, int64_t start_after_s) {
    posting_view_bench_post_spec spec = {.num = num, .channel = NEED_CHANNEL, .state = state, .text = "Post",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US + num,
                                         .event_start_utc = NEED_NOW + start_after_s};
    posting_view_bench_seed_post(&spec);
}

static void need_pub(uint32_t num, uint8_t state, uint8_t reason) {
    posting_view_bench_pub_spec spec = {.num = num, .channel = NEED_CHANNEL, .state = state, .reason = reason,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_seed_pub(&spec);
}

static void need_alert(uint32_t num, uint8_t kind) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[num];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->channel = NEED_CHANNEL;
    record->count = 1u;
    record->last_us = POSTING_VIEW_BENCH_BASE_US;
    posting_view_bench_id(record->subject, 0x10u, num);
    posting_view_bench_id(record->post_id, 0x10u, num);
}

static void need_draft(uint32_t num, uint8_t pictures, int64_t start_after_s) {
    need_post(num, EDITORIAL_POST_DRAFT, start_after_s);
    posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u].image_count = pictures;
    need_alert(num, POSTING_ALERT_DRAFT_WAIT);
}

static void need_know_event(uint32_t num, int64_t start_after_s) {
    posting_content_event *event = &posting_view_bench_content()->events[num];
    memset(event, 0, sizeof *event);
    posting_view_bench_id(event->event_id, 0x20u, num);
    event->used = 1u;
    event->has_core = 1u;
    event->start_utc = NEED_NOW + start_after_s;
    event->end_utc = event->start_utc + 3600;
}

static void need_open(ctest_t *test) {
    posting_content_channel *channel;
    CHECK(test, posting_view_bench_open(&need_bench));
    channel = &posting_view_bench_content()->channels[NEED_CHANNEL - 1];
    channel->has_desc = 1u;
    channel->desc.image_min = 1u;
}

static void need_rhythm(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = 1u, .channel = NEED_CHANNEL, .pref_hour = 9u};
    CHECK_EQ_U64(test, rules_apply_zone(posting_view_bench_rules(), &zone), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), NEED_CHANNEL, 1u), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_view_bench_rules(), &rhythm), RULES_OK);
}

static const char *need_read(ctest_t *test, uint8_t action, uint32_t num) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .action = action, .outcome = 1, .has_blob = 1, .count = 16u};
    posting_view_bench_id(ans.post_id, 0x10u, num);
    posting_view_bench_id(ans.event_id, 0x20u, num);
    CHECK_EQ_I64(test, posting_view_bench_render(&need_bench, &ans, NULL, 0), EVTEST_OK);
    return need_bench.rendered;
}

static bool need_says(ctest_t *test, uint8_t action, uint32_t num, const char *words) {
    return strstr(need_read(test, action, num), words) != NULL;
}

static void t_view_need_a_missing_picture_is_told_everywhere(ctest_t *test) {
    static const uint8_t actions[4] = {POSTING_TOOL_WAITING, POSTING_TOOL_WHERE, NEED_SHOW, POSTING_TOOL_ALERTS};
    need_open(test);
    need_know_event(1u, NEED_DAY);
    need_draft(1u, 0u, NEED_DAY);
    for (uint32_t index = 0; index < 4u; index++) {
        CHECK(test, need_says(test, actions[index], 1u, need_why));
        CHECK(test, strstr(need_bench.rendered, need_step) != NULL);
        CHECK(test, strstr(need_bench.rendered, "action=approve") == NULL);
    }
    CHECK(test, need_says(test, POSTING_TOOL_WAITING_ALL, 0u, "pictures_missing count=1 "));
    CHECK(test, strstr(need_bench.rendered, "drafts count=0 ") != NULL);
    posting_view_bench_posts()->entries[0].image_count = 1u;
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "action=show do=look at it with show; `approve` refuses this post now, and show says why"));
    CHECK(test, strstr(need_bench.rendered, "picture") == NULL);
    CHECK(test, need_says(test, POSTING_TOOL_WAITING_ALL, 0u, "pictures_missing count=0 "));
}

static void need_lose_the_answer(uint32_t num) {
    posting_content_pub *pub = &posting_view_bench_content()->pubs[0];
    memset(pub, 0, sizeof *pub);
    posting_view_bench_id(pub->post_id, 0x10u, num);
    posting_view_bench_id(pub->pub_id, 0x30u, num);
    pub->revision = 1u;
    pub->due_utc = NEED_NOW;
    pub->channel = NEED_CHANNEL;
    pub->state = EDITORIAL_PUB_WAITS_PERSON_STATE;
    pub->wait_reason = EDITORIAL_WAIT_UNKNOWN;
    pub->used = 1u;
}

static void t_view_need_a_lost_answer_goes_before_a_missing_picture(ctest_t *test) {
    static const uint8_t actions[2] = {POSTING_TOOL_WAITING, POSTING_TOOL_ALERTS};
    need_open(test);
    need_know_event(1u, NEED_DAY);
    need_draft(1u, 0u, NEED_DAY);
    need_lose_the_answer(1u);
    for (uint32_t index = 0; index < 2u; index++) {
        CHECK(test, need_says(test, actions[index], 1u, "action=resolve pub_id="));
        CHECK(test, strstr(need_bench.rendered, need_step) == NULL && strstr(need_bench.rendered, need_why) == NULL);
        CHECK(test, strstr(need_bench.rendered, "action=approve") == NULL);
    }
    CHECK(test, need_says(test, POSTING_TOOL_WAITING_ALL, 0u, "drafts count=1 "));
    CHECK(test, strstr(need_bench.rendered, "action=resolve pub_id=") != NULL);
}

static void need_viber_with_a_rule(posting_content_state *content) {
    static const char base[] = "https://media.example.test/";
    content->channels[NEED_CHANNEL - 1].desc.service = 2u;
    content->channels[NEED_CHANNEL - 1].desc.media_formats = 1u;
    content->places.routes[0] = (posting_route_row){.route_id = 1u, .channel = NEED_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                                    .enabled = 1u, .used = 1u, .lang = {'e', 'n'}};
    content->places.forms[0] = (posting_route_form){.route_id = 1u, .channel = NEED_CHANNEL, .enabled = 1u,
                                                    .parts = EDITORIAL_FORM_PART_DATE};
    content->has_image_base = 1u;
    content->image_base_bytes = sizeof base - 1u;
    memcpy(content->image_base, base, sizeof base - 1u);
}

static void need_webp_for_viber(ctest_t *test) {
    static const char address[] = "https://media.example.test/a.webp";
    posting_content_state *content = posting_view_bench_content();
    posting_content_event *event = &content->events[1];
    posting_content_post *post = &content->posts[0];
    memset(post, 0, sizeof *post);
    posting_view_bench_id(post->post_id, 0x10u, 1u);
    posting_view_bench_id(post->event_id, 0x20u, 1u);
    post->used = post->image_count = post->channel = NEED_CHANNEL;
    post->revision = 1u;
    post->state = EDITORIAL_POST_DRAFT;
    post->event_start_utc = event->start_utc;
    memcpy(post->lang, "en", 2u);
    memcpy(post->images, "poster", 6u);
    post->text_bytes = 4u;
    memcpy(post->text, "Post", 4u);
    event->brand = event->has_core = 1u;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    event->has_images = event->images_count = 1u;
    event->images[0].var_len = 6u;
    memcpy(event->images[0].variant, "poster", 6u);
    event->images[0].url_len = sizeof address - 1u;
    memcpy(event->images[0].url, address, sizeof address - 1u);
    need_viber_with_a_rule(content);
    CHECK(test, approval_words_picture_form(content, post->post_id) != 0);
}

static void need_told_everywhere_and_once(ctest_t *test, const char *why) {
    static const uint8_t actions[4] = {POSTING_TOOL_WAITING, POSTING_TOOL_WHERE, NEED_SHOW, POSTING_TOOL_ALERTS};
    for (uint32_t index = 0; index < 4u; index++) {
        const char *found;
        CHECK(test, need_says(test, actions[index], 1u, why));
        found = strstr(need_bench.rendered, why);
        CHECK(test, found != NULL && strstr(found + 1, why) == NULL);
        CHECK(test, strstr(need_bench.rendered, "action=approve") == NULL);
    }
    CHECK(test, need_says(test, POSTING_TOOL_WAITING_ALL, 0u, "pictures_missing count=1 "));
}

static void t_view_need_a_refused_picture_is_told_everywhere_and_once(ctest_t *test) {
    need_open(test);
    need_know_event(1u, NEED_DAY);
    need_draft(1u, 1u, NEED_DAY);
    need_webp_for_viber(test);
    need_told_everywhere_and_once(test, "this channel takes only pictures whose address ends in .jpg");
}

static void t_view_need_a_webp_without_a_picture_form_is_told(ctest_t *test) {
    posting_content_state *content = posting_view_bench_content();
    need_open(test);
    need_know_event(1u, NEED_DAY);
    need_draft(1u, 1u, NEED_DAY);
    need_webp_for_viber(test);
    content->channels[NEED_CHANNEL - 1].desc.service = 3u;
    need_told_everywhere_and_once(test, "Google does not take WebP pictures");
    CHECK(test, posting_route_take_prefix(&content->places, NEED_CHANNEL, core_str_from_cstr("as=jpeg/")));
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "action=show do=look at it with show; `approve` refuses this post now, and show says why"));
    CHECK(test, need_says(test, POSTING_TOOL_WAITING_ALL, 0u, "pictures_missing count=0 "));
}

static void need_asks_for_no_picture(ctest_t *test) {
    static const uint8_t actions[4] = {POSTING_TOOL_WAITING, POSTING_TOOL_WHERE, NEED_SHOW, POSTING_TOOL_ALERTS};
    for (uint32_t index = 0; index < 4u; index++) {
        (void)need_read(test, actions[index], 1u);
        CHECK(test, strstr(need_bench.rendered, "WebP") == NULL && strstr(need_bench.rendered, "a picture is missing") == NULL);
    }
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "action=show do=look at it with show; `approve` refuses this post now, and show says why"));
    CHECK(test, need_says(test, POSTING_TOOL_WAITING_ALL, 0u, "pictures_missing count=0 "));
}

static void t_view_need_a_new_text_for_a_live_post_needs_no_picture(ctest_t *test) {
    posting_content_state *content = posting_view_bench_content();
    need_open(test);
    need_know_event(1u, NEED_DAY);
    need_draft(1u, 1u, NEED_DAY);
    need_webp_for_viber(test);
    content->channels[NEED_CHANNEL - 1].desc.service = 3u;
    content->posts[0].older_live = 1u;
    need_told_everywhere_and_once(test, "Google does not take WebP pictures");
    content->channels[NEED_CHANNEL - 1].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    need_asks_for_no_picture(test);
    posting_view_bench_posts()->entries[0].image_count = 0u;
    need_asks_for_no_picture(test);
}

static void t_view_need_a_post_without_an_event_is_sent_to_edit(ctest_t *test) {
    need_open(test);
    need_draft(1u, 0u, NEED_DAY);
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "action=edit reason=a picture is missing"));
    CHECK(test, strstr(need_bench.rendered, "do=add a picture with edit, then approve it") != NULL);
}

static uint64_t need_count(const char *label) {
    char words[64];
    const char *found;
    uint64_t value = 0;
    (void)snprintf(words, sizeof words, "\n%s count=", label);
    found = strstr(need_bench.rendered, words);
    if (found == NULL) return UINT32_MAX;
    for (found += strlen(words); *found >= '0' && *found <= '9'; found++) value = value * 10u + (uint64_t)(*found - '0');
    return value;
}

static void need_one_of_each(void) {
    need_draft(1u, 0u, NEED_DAY);
    need_draft(2u, 1u, NEED_DAY);
    need_post(3u, EDITORIAL_POST_STALE_STATE, NEED_DAY);
    need_post(4u, EDITORIAL_POST_STALE_STATE, NEED_DAY);
    need_alert(4u, POSTING_ALERT_APPROVAL_LOST);
    need_post(5u, EDITORIAL_POST_SCHEDULED_STATE, NEED_DAY);
    need_alert(5u, POSTING_ALERT_POST_MISSED);
    for (uint32_t num = 6u; num <= 9u; num++) need_post(num, EDITORIAL_POST_SCHEDULED_STATE, NEED_DAY);
    need_pub(6u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_MANUAL);
    need_pub(7u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_CHALLENGE);
    need_pub(8u, EDITORIAL_PUB_UNKNOWN_STATE, 0u);
    need_pub(9u, EDITORIAL_PUB_FAILED_STATE, 0u);
    need_post(10u, EDITORIAL_POST_APPROVED_STATE, NEED_DAY);
}

static void t_view_need_every_waiting_row_is_in_one_group(ctest_t *test) {
    static const char *const labels[NEED_GROUPS] = {"pictures_missing", "drafts", "stale", "held_batches", "publications_wait",
                                                    "unknown", "manual_packs", "posts_stopped", "no_time", "posts_missed",
                                                    "plans_lost", "posts_failed", "posts_not_sent", "event_begun"};
    uint64_t sum = 0;
    need_open(test);
    need_one_of_each();
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 10\n"));
    CHECK(test, strstr(need_bench.rendered, "state=approved ts=") != NULL && strstr(need_bench.rendered, " action=schedule") != NULL);
    (void)need_read(test, POSTING_TOOL_WAITING_ALL, 0u);
    for (uint32_t index = 0; index < NEED_GROUPS; index++) {
        uint64_t count = need_count(labels[index]);
        CHECK_EQ_U64(test, count, index == 3u || index == 7u || index == 12u || index == 13u ? 0u : 1u);
        sum += count;
    }
    CHECK_EQ_U64(test, sum, 10);
}

static void t_view_need_many_drafts_are_one_alert(ctest_t *test) {
    need_open(test);
    for (uint32_t num = 1u; num <= NEED_MANY; num++) {
        need_know_event(num, (int64_t)(20u - num) * NEED_DAY);
        need_draft(num, num == 3u ? 0u : 1u, (int64_t)(20u - num) * NEED_DAY);
    }
    CHECK(test, need_says(test, POSTING_TOOL_ALERTS, 0u, "alerts: 1 dropped=0\nalert kind=drafts_wait channel=1 severity=person count=9 "));
    CHECK(test, strstr(need_bench.rendered,
                       "9 drafts wait for approval, a picture is missing for 1 of them, "
                       "approve refuses 8 of them action=waiting") != NULL);
    CHECK(test, strstr(need_bench.rendered, "the first of them: date=2027-01-26 08:00Z") != NULL);
    CHECK(test, strstr(need_bench.rendered, "kind=draft_wait ") == NULL);
}

static void t_view_need_a_draft_that_must_leave_soon_has_its_own_row(ctest_t *test) {
    need_open(test);
    need_rhythm(test);
    need_draft(1u, 1u, NEED_DAY);
    need_draft(2u, 1u, 10 * NEED_DAY);
    need_draft(3u, 1u, 20 * NEED_DAY);
    posting_view_bench_alerts()->missed_limit_s = 6u * 3600u;
    CHECK(test, need_says(test, POSTING_TOOL_ALERTS, 0u, "alerts: 2 dropped=0\n"));
    CHECK(test, strstr(need_bench.rendered, "kind=draft_wait subject=10000000000000000000000000000001 ") != NULL);
    CHECK(test, strstr(need_bench.rendered, "kind=drafts_wait channel=1 severity=person count=2 ") != NULL);
}

static void t_view_need_a_draft_names_the_time_that_approve_would_give(ctest_t *test) {
    need_open(test);
    need_rhythm(test);
    need_draft(1u, 1u, 10 * NEED_DAY);
    CHECK(test, need_says(test, NEED_SHOW, 1u, "proposed: Sunday, 24 January 2027 at 09:00, when it is approved\n"));
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, " proposed=2027-01-24 09:00 "));
    CHECK(test, need_says(test, POSTING_TOOL_APPROVE, 1u, "; planned for Sunday, 24 January 2027 at 09:00\n"));
    need_draft(2u, 1u, 10 * NEED_DAY);
    CHECK(test, need_says(test, NEED_SHOW, 1u, "proposed: Sunday, 24 January 2027 at 09:00, when the drafts of the whole week are approved;"
                                                " when only this one is approved, with the week's batch, at the latest on "));
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, " proposed=2027-01-24 09:00 with the whole week, at the latest 2027-01-25 "));
    posting_view_bench_posts()->entries[1].state = EDITORIAL_POST_APPROVED_STATE;
    CHECK(test, need_says(test, POSTING_TOOL_APPROVE, 1u, "; planned for Sunday, 24 January 2027 at 09:00\n"));
}

static void t_view_need_a_channel_without_a_batch_proposes_its_rhythm(ctest_t *test) {
    need_open(test);
    need_rhythm(test);
    CHECK_EQ_U64(test, rules_apply_week_batch(posting_view_bench_rules(), NEED_CHANNEL, 0u), RULES_OK);
    need_draft(1u, 1u, 10 * NEED_DAY);
    CHECK(test, need_says(test, NEED_SHOW, 1u, "proposed: Sunday, 24 January 2027 at 09:00, when it is approved and then scheduled\n"));
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, " proposed=2027-01-24 09:00 "));
    posting_view_bench_posts()->entries[0].event_start_utc = NEED_NOW + 7200;
    CHECK(test, need_says(test, NEED_SHOW, 1u, "proposed: "));
}

static void t_view_need_a_pack_of_an_event_that_is_over_can_be_closed(ctest_t *test) {
    need_open(test);
    need_post(1u, EDITORIAL_POST_SCHEDULED_STATE, NEED_DAY);
    need_pub(1u, EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_MANUAL);
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, " do=post it by hand, manual_pack shows it; "));
    posting_view_bench_posts()->entries[0].event_start_utc = NEED_NOW - 3 * NEED_DAY;
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 1\n"));
    CHECK(test, strstr(need_bench.rendered, "over: call manual_posted if it was posted, else manual_skip") != NULL);
    posting_view_bench_pubs()->records[0].state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, need_says(test, POSTING_TOOL_WAITING, 0u, "waiting: 0\n"));
}

static void t_view_need_a_post_gone_or_taken_down_names_the_way_back(ctest_t *test) {
    need_open(test);
    need_post(1u, EDITORIAL_POST_SCHEDULED_STATE, NEED_DAY);
    need_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    publications_record *online = &posting_view_bench_pubs()->records[0];
    CHECK(test, publications_key(online->post_id, posting_view_bench_posts()->entries[0].revision, NEED_CHANNEL, online->pub_id));
    need_alert(1u, POSTING_ALERT_POST_GONE);
    CHECK(test, need_says(test, NEED_SHOW, 1u, "\ndo: open the channel and look; only if the post is really gone: withdraw it, call edit"));
    CHECK(test, need_says(test, POSTING_TOOL_ALERTS, 0u, " action=show post_id=10000000000000000000000000000001 do=open the channel"));
    CHECK(test, strstr(need_bench.rendered, "; at the end switch publishing on with switch_set, until then nothing goes out there") != NULL);
    CHECK(test, strstr(need_bench.rendered, "approve it and schedule it again") != NULL);
    need_alert(1u, POSTING_ALERT_REJECTED_AFTER);
    CHECK(test, need_says(test, POSTING_TOOL_ALERTS, 0u, "approve it and schedule it again; or only withdraw it"));
    CHECK(test, need_says(test, NEED_SHOW, 1u, "\ndo: open the channel and look whether it is still online; then withdraw it, call edit"));
    CHECK(test, need_says(test, POSTING_TOOL_WHERE, 1u, " needs=the channel has rejected it and does not say whether an older "
                                                    "version is online do=open the channel"));
}

static void t_view_need_a_post_gone_after_the_start_is_not_sent_again(ctest_t *test) {
    static const uint8_t kinds[2] = {POSTING_ALERT_POST_GONE, POSTING_ALERT_REJECTED_AFTER};
    need_open(test);
    need_post(1u, EDITORIAL_POST_SCHEDULED_STATE, -3600);
    need_pub(1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    for (uint32_t index = 0; index < 2u; index++) {
        need_alert(1u, kinds[index]);
        CHECK(test, need_says(test, NEED_SHOW, 1u, "\ndo: open the channel and look"));
        CHECK(test, strstr(need_bench.rendered, "the event has begun, so it is not sent a second time") != NULL);
        CHECK(test, strstr(need_bench.rendered, "schedule it again") == NULL);
        CHECK(test, need_says(test, POSTING_TOOL_ALERTS, 0u, " action=show post_id=10000000000000000000000000000001 do=open the channel"));
        CHECK(test, strstr(need_bench.rendered, "the event has begun, so it is not sent a second time") != NULL);
        CHECK(test, strstr(need_bench.rendered, "schedule it again") == NULL);
    }
}

CTEST_SUITE("posting_view_need",
            {"a_lost_answer_goes_before_a_missing_picture", t_view_need_a_lost_answer_goes_before_a_missing_picture},
            {"a_missing_picture_is_told_everywhere", t_view_need_a_missing_picture_is_told_everywhere},
            {"a_refused_picture_is_told_everywhere_and_once", t_view_need_a_refused_picture_is_told_everywhere_and_once},
            {"a_webp_without_a_picture_form_is_told", t_view_need_a_webp_without_a_picture_form_is_told},
            {"a_new_text_for_a_live_post_needs_no_picture", t_view_need_a_new_text_for_a_live_post_needs_no_picture},
            {"a_post_without_an_event_is_sent_to_edit", t_view_need_a_post_without_an_event_is_sent_to_edit},
            {"every_waiting_row_is_in_one_group", t_view_need_every_waiting_row_is_in_one_group},
            {"many_drafts_are_one_alert", t_view_need_many_drafts_are_one_alert},
            {"a_draft_that_must_leave_soon_has_its_own_row", t_view_need_a_draft_that_must_leave_soon_has_its_own_row},
            {"a_draft_names_the_time_that_approve_would_give", t_view_need_a_draft_names_the_time_that_approve_would_give},
            {"a_channel_without_a_batch_proposes_its_rhythm", t_view_need_a_channel_without_a_batch_proposes_its_rhythm},
            {"a_pack_of_an_event_that_is_over_can_be_closed", t_view_need_a_pack_of_an_event_that_is_over_can_be_closed},
            {"a_post_gone_or_taken_down_names_the_way_back", t_view_need_a_post_gone_or_taken_down_names_the_way_back},
            {"a_post_gone_after_the_start_is_not_sent_again", t_view_need_a_post_gone_after_the_start_is_not_sent_again})
