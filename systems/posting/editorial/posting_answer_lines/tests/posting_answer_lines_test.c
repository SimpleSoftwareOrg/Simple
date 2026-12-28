#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

static posts_state test_posts;
static drafting_state test_drafting;
static posting_alerts_state test_alerts;
static posting_content_state test_content;
static posts_entry test_entry;
static char test_text_buf[1024];

static posting_view_buf test_reset_buf(void) {
    memset(test_text_buf, 0, sizeof test_text_buf);
    return (posting_view_buf){.data = test_text_buf, .cap = sizeof test_text_buf};
}

static void test_fill_id(uint8_t dest[EDITORIAL_ID_BYTES], uint8_t value) {
    memset(dest, value, EDITORIAL_ID_BYTES);
}

static void posting_answer_lines_test_written_and_show(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    memset(&test_entry, 0, sizeof test_entry);
    memset(&test_content, 0, sizeof test_content);
    test_entry.state = EDITORIAL_POST_DRAFT;
    test_entry.origin = EDITORIAL_ORIGIN_PERSON;
    test_entry.editor = 42u;
    test_entry.updated_us = 1700000000LL * 1000000LL;
    test_entry.channel = 3u;
    test_entry.revision = 2u;
    memcpy(test_entry.lang, "en", EDITORIAL_LANG_BYTES);
    test_fill_id(test_entry.post_id, 0x11u);
    test_fill_id(test_entry.event_id, 0x22u);
    posting_answer_lines_put_written(&buf, &test_content, &test_entry);
    CHECK(test, strstr(buf.data, "written: by person 42 on ") != NULL);
    buf = test_reset_buf();
    posting_answer_lines_put_show_head(&buf, &test_entry);
    CHECK_EQ_STR(test, buf.data,
                 "post: 11111111111111111111111111111111\nevent: 22222222222222222222222222222222\n"
                 "channel: 3\nlang: en\nrevision: 2\nstate: ");
}

static void posting_answer_lines_test_replaced_and_pubs(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    editorial_posting_answered answer = {.revision = 3u};
    posting_answer_lines_pub_row row = {0};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    posts_init(&test_posts);
    memset(&test_content, 0, sizeof test_content);
    test_fill_id(answer.post_id, 0x12u);
    test_fill_id(pub_id, 0x33u);
    test_posts.entries[0].state = EDITORIAL_POST_DRAFT;
    test_posts.entries[0].origin = EDITORIAL_ORIGIN_PERSON;
    test_posts.entries[0].editor = 7u;
    test_posts.entries[0].revision = 1u;
    test_posts.entries[0].text_bytes = 5u;
    test_fill_id(test_posts.entries[0].post_id, 0x12u);
    memcpy(test_posts.texts[0], "hello", 5u);
    posting_answer_lines_put_replaced(&buf, &test_content, &test_posts, &answer);
    CHECK(test, strstr(buf.data, "replaced: this new text takes the place of the one that person 7 wrote") != NULL);
    buf = test_reset_buf();
    row = (posting_answer_lines_pub_row){.pub_id = pub_id, .revision = 4u, .channel = 2u};
    posting_answer_lines_put_pub_prefix(&buf, &row);
    posting_answer_lines_put_more_pubs(&buf, 20u, 16u);
    CHECK_EQ_STR(test, buf.data, "pub 33333333333333333333333333333333 rev=4 ch=2 state=more_publications=4\n");
    buf = test_reset_buf();
    posting_answer_lines_put_more_pubs(&buf, 16u, 16u);
    CHECK_EQ_U64(test, buf.used, 0u);
}

static void posting_answer_lines_test_gone_and_differs(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    test_fill_id(pub_id, 0x44u);
    memset(&test_content, 0, sizeof test_content);
    posting_answer_lines_put_gone(&buf, core_str_from_cstr("9988"), false);
    CHECK_EQ_STR(test, buf.data, "gone, the message is no longer on the channel");
    buf = test_reset_buf();
    posting_answer_lines_put_gone(&buf, core_str_from_cstr("9988"), true);
    CHECK(test, strstr(buf.data, "live, but a look did not find message 9988") != NULL);
    buf = test_reset_buf();
    posting_answer_lines_put_left_typed(&buf, core_str_from_cstr("9988"), true);
    CHECK(test, strstr(buf.data, "but a look did not find message 9988") != NULL);
    buf = test_reset_buf();
    posting_answer_lines_put_what_differs(&buf, &test_content, pub_id);
    CHECK_EQ_STR(test, buf.data, "; whether it names the right start and title is not known");
    buf = test_reset_buf();
    posting_answer_lines_put_service_gone(&buf, &test_content, 1700000000LL);
    CHECK(test, strstr(buf.data, "gone, the service no longer has the post, found ") != NULL);
}

static void posting_answer_lines_test_wanted_again(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    memset(&test_content, 0, sizeof test_content);
    posting_answer_lines_put_wanted_again(&buf, &test_content, 0, EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK_EQ_U64(test, buf.used, 0u);
    posting_answer_lines_put_wanted_again(&buf, &test_content, 1700000000LL * 1000000LL,
                                          EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK(test, strstr(buf.data, "online: this post was withdrawn and is wanted again") != NULL);
}

static void posting_answer_lines_test_draft_join(ctest_t *test) {
    int64_t ranks[4] = {30, 10, 20, 40};
    uint8_t members[4] = {2u, 2u, 2u, 5u};
    posting_answer_lines_draft_join join = {.ranks = ranks, .out_ranks = ranks, .members = members,
                                            .cap = 4u, .channel = 2u};
    CHECK_EQ_U64(test, posting_answer_lines_draft_leader(ranks, members, 4u, 2u), 1u);
    CHECK_EQ_U64(test, posting_answer_lines_draft_leader(ranks, members, 4u, 9u), 4u);
    posting_answer_lines_join_drafts(&join);
    CHECK_EQ_I64(test, ranks[0], POSTING_ORDER_HIDDEN);
    CHECK_EQ_I64(test, ranks[1], 10);
    CHECK_EQ_I64(test, ranks[2], POSTING_ORDER_HIDDEN);
    join.channel = 5u;
    posting_answer_lines_join_drafts(&join);
    CHECK_EQ_U64(test, members[3], 0u);
}

static void posting_answer_lines_test_alerts_and_needs(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    posting_alert_record record = {.kind = POSTING_ALERT_POST_MISSED, .severity = POSTING_ALERT_SEVERITY_PERSON,
                                   .channel = 2u, .active = 1u};
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_answer_lines_leaving leaving = {0};
    test_fill_id(record.subject, 0x55u);
    test_fill_id(record.post_id, 0x66u);
    test_fill_id(event_id, 0x77u);
    posting_answer_lines_alert_id(&buf, &record, event_id);
    CHECK(test, strstr(buf.data, "alert kind=post_missed subject=55555555555555555555555555555555") != NULL);
    buf = test_reset_buf();
    posting_answer_lines_alert_addr(&buf, core_str_from_cstr("https://example.invalid/p"),
                                    core_str_from_cstr("77"), true);
    CHECK_EQ_STR(test, buf.data, " address=https://example.invalid/p");
    buf = test_reset_buf();
    posting_answer_lines_alert_addr(&buf, (core_str_t){NULL, 0}, core_str_from_cstr("77"), true);
    CHECK_EQ_STR(test, buf.data, " message=77");
    buf = test_reset_buf();
    posting_answer_lines_put_alerts_head(&buf, 5u, 2u);
    CHECK_EQ_STR(test, buf.data, "alerts: 5 dropped=2\n");
    buf = test_reset_buf();
    leaving = (posting_answer_lines_leaving){.pub_id = record.subject, .event_id = event_id, .channel = 2u,
                                             .asks_nothing = 1u, .goes_alone = 1u};
    posting_answer_lines_put_leaving_alert(&buf, &leaving);
    CHECK(test, strstr(buf.data, "severity=info reason=the post was withdrawn;") != NULL);
}

static void posting_answer_lines_test_settle_and_missed(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    posting_alert_record missed = {.kind = POSTING_ALERT_POST_MISSED, .active = 1u};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_alerts_init(&test_alerts);
    test_fill_id(pub_id, 0x81u);
    test_fill_id(post_id, 0x82u);
    test_fill_id(missed.post_id, 0x82u);
    CHECK(test, !posting_answer_lines_has_own_alert(&test_alerts, pub_id));
    test_alerts.records[0].active = 1u;
    test_alerts.records[0].kind = POSTING_ALERT_PUB_WAIT;
    memcpy(test_alerts.records[0].subject, pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_answer_lines_has_own_alert(&test_alerts, pub_id));
    posting_answer_lines_put_answer_step(&buf, EDITORIAL_PUB_WAITS_PERSON_STATE, pub_id, post_id);
    CHECK_EQ_STR(test, buf.data, " action=resolve pub_id=81818181818181818181818181818181");
    buf = test_reset_buf();
    posting_answer_lines_put_settle_show(&buf, post_id, pub_id);
    CHECK(test, strstr(buf.data, "first settle whether the post is online:") != NULL);
    buf = test_reset_buf();
    CHECK(test, posting_answer_lines_put_missed_action(&buf, &missed));
    CHECK(test, strstr(buf.data, " action=schedule post_id=82828282828282828282828282828282") != NULL);
}

static void posting_answer_lines_test_desk_and_looks(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    posting_alerts_init(&test_alerts);
    posts_init(&test_posts);
    posting_answer_lines_put_left_reason(&buf, false, core_str_from_cstr("55"));
    CHECK(test, strstr(buf.data, " old_message=55") != NULL);
    posting_answer_lines_put_desk_note(&buf, core_str_from_cstr("bad"));
    CHECK(test, strstr(buf.data, " reason=desk_content (bad)") != NULL);
    posting_answer_lines_put_looks_count(&buf, 1u);
    CHECK(test, strstr(buf.data, "; Simple looked 1 time") != NULL);
    posting_answer_lines_append_needs(&buf, &test_alerts, &test_posts, 16u);
    CHECK(test, buf.used > 0u);
}

static void posting_answer_lines_test_where_lines(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t hash[IO_HASH_BYTES];
    memset(&test_entry, 0, sizeof test_entry);
    test_entry.channel = 4u;
    test_entry.lang[0] = 'e';
    test_entry.lang[1] = 'n';
    test_entry.revision = 3u;
    test_fill_id(test_entry.post_id, 0x91u);
    test_fill_id(event_id, 0x92u);
    memset(hash, 0xABu, sizeof hash);
    CHECK_EQ_I64(test, posting_answer_lines_where_rank(&test_entry), ((int64_t)4 << 16) | ('e' << 8) | 'n');
    posting_answer_lines_where_head(&buf, &test_entry);
    CHECK_EQ_STR(test, buf.data, "ch=4 lang=en post=91919191919191919191919191919191 rev=3 post_state=");
    buf = test_reset_buf();
    posting_answer_lines_where_stop(&buf, 1u, 7u);
    posting_answer_lines_where_gone(&buf, true, 100);
    CHECK(test, strstr(buf.data, "site=7 not_found=1 not_found_utc=100") != NULL);
    buf = test_reset_buf();
    posting_answer_lines_where_blob(&buf, event_id, 20u);
    posting_answer_lines_where_ref(&buf, hash, 12u, true);
    CHECK(test, strstr(buf.data, "rows=20\nlist_blob: ") != NULL);
    CHECK(test, strstr(buf.data, " bytes=12 truncated=1\n") != NULL);
}

static void posting_answer_lines_test_waiting_lines(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    const int64_t post_rank[3] = {1, POSTING_ORDER_HIDDEN, 2};
    const int64_t pub_rank[2] = {POSTING_ORDER_HIDDEN, 0};
    posting_when_moment shown = {.year = 2026u, .month = 12u, .day = 25u, .weekday = 4u, .is_local = 1u};
    memset(&test_drafting, 0, sizeof test_drafting);
    posting_answer_lines_put_shown_day(&buf, &shown);
    CHECK_EQ_STR(test, buf.data, ", and its sheet said Friday, 25 December 2026");
    CHECK_EQ_U64(test, posting_answer_lines_count_ranked(post_rank, 3u, pub_rank, 2u), 3u);
    buf = test_reset_buf();
    posting_answer_lines_put_waiting_head(&buf, 3u);
    CHECK_EQ_STR(test, buf.data, "waiting: 3\n");
    CHECK(test, !posting_answer_lines_say_new_place(&buf, &test_posts, &test_drafting,
                                                    core_str_from_cstr("short")));
}

static void posting_answer_lines_test_labels_and_need(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    posting_parts parts = {0};
    need_words_post post = {.state = EDITORIAL_POST_DRAFT, .no_text = 1u};
    posting_answer_lines_need_out out = {
        .post = &post,
        .why_label = "\nneeds: ",
        .step_label = "\ndo: ",
        .end = "\n",
        .why_part = POSTING_PART_REASON,
        .step_part = POSTING_PART_DO,
        .need = need_words_of(&post),
    };
    buf.parts = &parts;
    CHECK_EQ_U64(test, (uint64_t)posting_answer_lines_label_part("\nneeds: "), POSTING_PART_REASON);
    CHECK_EQ_U64(test, (uint64_t)posting_answer_lines_label_part(" do="), POSTING_PART_DO);
    CHECK_EQ_U64(test, (uint64_t)posting_answer_lines_label_part("; "), POSTING_PART_NONE);
    posting_answer_lines_put_need_text(&buf, &out);
    CHECK(test, posting_view_buf_part_of(&buf, POSTING_PART_REASON).len > 0u);
    CHECK(test, posting_view_buf_part_of(&buf, POSTING_PART_DO).len > 0u);
}

static void t_answer_lines_count_the_stops_of_one_kind(ctest_t *test) {
    static posting_alerts_state alerts;
    posting_group group = {.count = 9u};
    posting_answer_lines_scan_stops(&alerts, POSTING_ALERT_CHANNEL_HALTED, &group);
    CHECK_EQ_U64(test, group.count, 0u);
    alerts.records[1] = (posting_alert_record){.active = 1u, .kind = POSTING_ALERT_CHANNEL_HALTED, .channel = 4u, .reason = 2u, .first_us = 50000000};
    alerts.records[2] = (posting_alert_record){.active = 1u, .kind = POSTING_ALERT_DESK_STOPPED, .site_id = 3u, .first_us = 10000000};
    alerts.records[3] = (posting_alert_record){.kind = POSTING_ALERT_CHANNEL_HALTED, .channel = 5u, .first_us = 10000000};
    posting_answer_lines_scan_stops(&alerts, posting_answer_lines_stops[1].kind, &group);
    CHECK(test, group.count == 1u && group.channel == 4u && group.reason == 2u && group.oldest_us == 50000000);
    posting_answer_lines_scan_stops(&alerts, posting_answer_lines_stops[0].kind, &group);
    CHECK(test, group.count == 1u && group.site_id == 3u);
    CHECK_EQ_STR(test, posting_answer_lines_stops[0].line.label, "desk_runs");
    CHECK_EQ_STR(test, posting_answer_lines_stops[1].line.label, "channels_halted");
}

static void t_answer_lines_walk_the_posts_of_one_event(ctest_t *test) {
    static const uint8_t channels[] = {3u, 1u, 2u, 1u};
    static const uint8_t events[] = {0x71u, 0x71u, 0x72u, 0x72u};
    static const uint32_t wanted[] = {1u, 0u};
    static posting_order_key walk_keys[POSTING_ORDER_PAGE_MAX];
    posting_order_page page;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posts_init(&test_posts);
    for (uint32_t slot = 0; slot < 4u; slot++) {
        test_posts.entries[slot].state = EDITORIAL_POST_DRAFT;
        test_posts.entries[slot].channel = channels[slot];
        test_fill_id(test_posts.entries[slot].event_id, events[slot]);
        memset(test_posts.entries[slot].post_id, (int)(slot + 1u), EDITORIAL_ID_BYTES);
    }
    test_fill_id(event_id, 0x71u);
    CHECK(test, posting_order_page_init(&page, walk_keys, POSTING_ORDER_PAGE_MAX, NULL));
    posting_answer_lines_offer_of_event(&test_posts, event_id, &page);
    CHECK_EQ_U64(test, page.count, 2u);
    for (uint32_t step = 0; step < 2u; step++) {
        CHECK_EQ_U64(test, page.items[step].slot, wanted[step]);
    }
}

static void t_answer_lines_older_uses_online_part_unmarked(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    posting_parts parts = {0};
    posting_answer_lines_need_out out = {
        .why_part = POSTING_PART_REASON,
        .older_message = NEED_WORDS_MESSAGE_GONE,
        .is_show = 1u,
    };
    buf.parts = &parts;
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, posting_view_buf_part_of(&buf, POSTING_PART_ONLINE).len > 0u);
    CHECK_EQ_U64(test, parts.flags, 0u);
    CHECK_EQ_U64(test, parts.against_yes, 0u);
    parts = (posting_parts){0};
    buf.used = 0u;
    out.is_show = 0u;
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, posting_view_buf_part_of(&buf, POSTING_PART_ONLINE).len > 0u);
    CHECK_EQ_U64(test, parts.flags, 0u);
    CHECK_EQ_U64(test, parts.against_yes, 0u);
}

static void t_answer_lines_gone_sentence(ctest_t *test) {
    static const char want_ahead[] =
        "look first: a later look did not find the message on the channel; "
        "open the channel and look; only if the post is really gone: withdraw it, "
        "call edit, approve it and schedule it again; "
        "if it is there, call resolve with the pub_id of this publication and outcome online";
    static const char want_begun[] =
        "look first: a later look did not find the message on the channel; "
        "open the channel and look; only if the post is really gone: withdraw it; "
        "the event has begun, so it is not sent a second time; "
        "if it is there, call resolve with the pub_id of this publication and outcome online";
    static const char want_with_id[] =
        "if it is there, call resolve with pub_id=01010101010101010101010101010101 and outcome online";
    uint8_t gone_id[EDITORIAL_ID_BYTES];
    need_words_post post = {.has_begun = 0u};
    posting_answer_lines_need_out out = {.post = &post, .why_part = POSTING_PART_REASON,
                                         .older_message = NEED_WORDS_MESSAGE_GONE, .is_show = 1u};
    posting_view_buf buf = test_reset_buf();
    memset(gone_id, 0x01, sizeof gone_id);
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, strstr(test_text_buf, want_ahead) != NULL);
    buf = test_reset_buf();
    post.has_begun = 1u;
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, strstr(test_text_buf, want_begun) != NULL);
    buf = test_reset_buf();
    out.gone_pub_id = gone_id;
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, strstr(test_text_buf, want_with_id) != NULL);
}

static const char TEST_CLOSED_AHEAD[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "the new text goes out as a new post; "
    "if you see the message on the channel all the same, delete it there by hand before you approve\n";
static const char TEST_CLOSED_BEGUN[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "if you see the message on the channel all the same, delete it there by hand\n";

static void t_answer_lines_service_closed_sentence(ctest_t *test) {
    uint8_t gone_id[EDITORIAL_ID_BYTES];
    need_words_post post = {.has_begun = 0u};
    posting_answer_lines_need_out out = {.post = &post, .gone_pub_id = gone_id,
                                         .why_part = POSTING_PART_REASON,
                                         .older_message = NEED_WORDS_MESSAGE_GONE,
                                         .is_show = 1u, .service_closed = 1u};
    posting_view_buf buf = test_reset_buf();
    memset(gone_id, 0x02, sizeof gone_id);
    posting_answer_lines_put_older(&buf, &out);
    CHECK_EQ_STR(test, test_text_buf, TEST_CLOSED_AHEAD);
    buf = test_reset_buf();
    post.has_begun = 1u;
    posting_answer_lines_put_older(&buf, &out);
    CHECK_EQ_STR(test, test_text_buf, TEST_CLOSED_BEGUN);
    buf = test_reset_buf();
    out.service_closed = 0u;
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, strstr(test_text_buf, "call resolve with pub_id=") != NULL);
    buf = test_reset_buf();
    out.service_closed = 1u;
    out.older_message = NEED_WORDS_MESSAGE_REJECTED;
    posting_answer_lines_put_older(&buf, &out);
    CHECK(test, strstr(test_text_buf, "the channel has rejected the message that is online") != NULL);
}

static void t_answer_lines_deny_draft_step(ctest_t *test) {
    static const char want_do[] =
        "look at it with show; `approve` refuses this post now, and show says why";
    posting_view_buf buf = test_reset_buf();
    lost_words_step approve = {.action = "approve", .todo = "ok"};
    lost_words_step edit = {.action = "edit", .todo = "fix"};
    lost_words_step denied = posting_answer_lines_deny_draft(approve, EDITORIAL_POST_DRAFT, true, NEED_WORDS_MESSAGE_FINE);
    CHECK_EQ_STR(test, denied.action, "show");
    CHECK_EQ_STR(test, denied.todo, want_do);
    CHECK(test, posting_answer_lines_is_deny_do(core_str_from_cstr(want_do)));
    CHECK(test, !posting_answer_lines_is_deny_do(core_str_from_cstr("fix")));
    CHECK(test, !posting_answer_lines_is_deny_do((core_str_t){NULL, 0u}));
    posting_answer_lines_deny_do(&buf, denied);
    CHECK(test, strstr(test_text_buf, " do=look at it with show; `approve` refuses this post now, and show says why") != NULL);
    denied = posting_answer_lines_deny_draft(approve, EDITORIAL_POST_DRAFT, true, NEED_WORDS_MESSAGE_GONE);
    CHECK_EQ_STR(test, denied.action, "show");
    CHECK(test, denied.todo == NULL);
    buf = test_reset_buf();
    posting_answer_lines_deny_do(&buf, denied);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK_EQ_STR(test, posting_answer_lines_deny_draft(approve, EDITORIAL_POST_DRAFT, false, NEED_WORDS_MESSAGE_FINE).action, "approve");
    CHECK_EQ_STR(test, posting_answer_lines_deny_draft(edit, EDITORIAL_POST_DRAFT, true, NEED_WORDS_MESSAGE_FINE).action, "edit");
    CHECK_EQ_STR(test, posting_answer_lines_deny_draft(approve, EDITORIAL_POST_STALE_STATE, true, NEED_WORDS_MESSAGE_FINE).action, "show");
    CHECK_EQ_STR(test, posting_answer_lines_deny_draft(approve, EDITORIAL_POST_STALE_STATE, false, NEED_WORDS_MESSAGE_FINE).action, "approve");
}

static void t_answer_lines_seen_and_scheduled(ctest_t *test) {
    posting_view_buf buf = test_reset_buf();
    posting_when_plan plan = {.kind = POSTING_WHEN_PLAN_HELD, .approved = 1u, .total = 2u};
    posting_answer_lines_put_seen(&buf, 0u, true, true);
    CHECK_EQ_STR(test, test_text_buf, " confirmed=0 note=in review by Google, not yet seen online");
    buf = test_reset_buf();
    posting_answer_lines_put_seen(&buf, 1u, false, false);
    CHECK_EQ_STR(test, test_text_buf, " confirmed=1");
    buf = test_reset_buf();
    posting_answer_lines_put_seen(&buf, 0u, true, false);
    CHECK_EQ_STR(test, test_text_buf, " confirmed=0 note=not yet seen online, look there");
    buf = test_reset_buf();
    posting_answer_lines_put_unseen(&buf, 0u, 0u);
    CHECK_EQ_U64(test, buf.used, 0u);
    posting_answer_lines_put_unseen(&buf, 3u, 1u);
    CHECK_EQ_STR(test, test_text_buf,
                 "not_seen_online count=3 in_review_by_google=1 action=none "
                 "(live, but no look has seen them online yet; show and where say which)\n");
    buf = test_reset_buf();
    CHECK(test, !posting_answer_lines_say_scheduled(&buf, &plan, true));
    CHECK_EQ_STR(test, test_text_buf,
                 "It leaves the week's batch; the other approved posts of that week still wait.\n");
    buf = test_reset_buf();
    CHECK(test, posting_answer_lines_say_scheduled(&buf, &plan, false));
    CHECK(test, strstr(test_text_buf, "Nothing changed: this post stays ") == test_text_buf);
    CHECK(test, strstr(test_text_buf, "call schedule with at \"YYYY-MM-DD HH:MM\" or \"now\".\n") != NULL);
}

CTEST_SUITE("posting_answer_lines",
            {"count_the_stops_of_one_kind", t_answer_lines_count_the_stops_of_one_kind},
            {"walk_the_posts_of_one_event", t_answer_lines_walk_the_posts_of_one_event},
            {"written_and_show", posting_answer_lines_test_written_and_show},
            {"replaced_and_pubs", posting_answer_lines_test_replaced_and_pubs},
            {"gone_and_differs", posting_answer_lines_test_gone_and_differs},
            {"wanted_again", posting_answer_lines_test_wanted_again},
            {"draft_join", posting_answer_lines_test_draft_join},
            {"alerts_and_needs", posting_answer_lines_test_alerts_and_needs},
            {"settle_and_missed", posting_answer_lines_test_settle_and_missed},
            {"desk_and_looks", posting_answer_lines_test_desk_and_looks},
            {"where_lines", posting_answer_lines_test_where_lines},
            {"waiting_lines", posting_answer_lines_test_waiting_lines},
            {"labels_and_need", posting_answer_lines_test_labels_and_need},
            {"older_uses_online_part_unmarked", t_answer_lines_older_uses_online_part_unmarked},
            {"gone_sentence", t_answer_lines_gone_sentence},
            {"service_closed_sentence", t_answer_lines_service_closed_sentence},
            {"deny_draft_step", t_answer_lines_deny_draft_step},
            {"seen_and_scheduled", t_answer_lines_seen_and_scheduled})
