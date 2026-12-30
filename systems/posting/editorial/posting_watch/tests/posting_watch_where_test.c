#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench posting_view_where_bench;

static void posting_view_where_seed_post(uint32_t num, uint8_t channel, uint8_t state,
                                         const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    posting_view_bench_post_spec spec = {.num = num, .channel = channel, .state = state, .text = "Post",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    posting_view_bench_seed_post(&spec);
    memcpy(posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u].event_id,
           event_id, EDITORIAL_ID_BYTES);
}

static void posting_view_where_seed_pub(uint32_t num, uint8_t channel, uint8_t state, const char *url) {
    posting_view_bench_pub_spec spec = {.num = num, .channel = channel, .state = state,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US, .url = url};
    posting_view_bench_seed_pub(&spec);
}

static uint32_t posting_view_where_count_text(const char *needle) {
    size_t len = strlen(needle);
    uint32_t found = 0;
    const char *cursor = posting_view_where_bench.rendered;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        found += 1u;
        cursor += len;
    }
    return found;
}

static void posting_view_where_open(ctest_t *test, editorial_posting_answered *ans, uint32_t event_num) {
    memset(ans, 0, sizeof *ans);
    ans->call.ticket = (call_ticket){.conn = 1, .person = 1, .caller = 1};
    ans->call.address = (call_address){.system = 1, .slot = 1};
    ans->action = 8;
    ans->outcome = 1;
    CHECK(test, posting_view_bench_open(&posting_view_where_bench));
    posting_view_bench_id(ans->event_id, 0x20u, event_num);
}

static void posting_view_where_seed_channel(uint8_t channel, uint8_t outcome_class, uint8_t service) {
    posting_content_channel *slot = &posting_view_bench_content()->channels[channel - 1u];
    slot->has_desc = 1u;
    slot->desc.channel = channel;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.outcome_class = outcome_class;
    slot->desc.service = service;
    slot->desc.enabled = 1u;
}

static void posting_view_where_seed_gone(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                         uint8_t channel, int64_t gone_utc) {
    channels_gone event;
    ev_head head;
    memset(&event, 0, sizeof event);
    memset(&head, 0, sizeof head);
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    event.gone_utc = gone_utc;
    event.channel = channel;
    event.step = 1u;
    event.absent_count = 2u;
    head.kind = CHANNELS_GONE;
    head.len = (uint32_t)sizeof event;
    CHECK(test, pub_marks_fold(posting_view_bench_marks(), &head, &event));
}

static void t_where_shows_gone_and_unwatched(ctest_t *test) {
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_open(test, &ans, 50u);
    posting_view_where_seed_channel(1u, 1u, 1u);
    posting_view_where_seed_channel(2u, 2u, 1u);
    posting_view_where_seed_channel(3u, 1u, 3u);
    posting_view_where_seed_post(1u, 1u, 3u, ans.event_id);
    posting_view_where_seed_post(2u, 2u, 3u, ans.event_id);
    posting_view_where_seed_post(3u, 3u, 3u, ans.event_id);
    posting_view_where_seed_pub(1u, 1u, 3u, "https://post.example/gone");
    posting_view_where_seed_pub(2u, 2u, 3u, "https://post.example/unwatched");
    posting_view_where_seed_pub(3u, 3u, 3u, "https://post.example/watched");
    posting_view_where_seed_gone(test, pubs->records[0].pub_id, 1u, 12345);
    pubs->records[0].confirmed = 1u;
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(posting_view_where_bench.rendered, "gone=1 gone_utc=12345") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "address=https://post.example/gone") != NULL);
    CHECK_EQ_U64(test, posting_view_where_count_text("watch=unwatched (channel cannot be asked)"), 1u);
    CHECK(test, strstr(posting_view_where_bench.rendered, "ch=3 ") != NULL);
}

static void posting_view_where_seed_unseen(ctest_t *test, editorial_posting_answered *ans) {
    posting_view_where_open(test, ans, 53u);
    posting_view_where_seed_channel(1u, EDITORIAL_CLASS_LISTING, CHANNELS_SERVICE_BUSINESS);
    posting_view_where_seed_channel(2u, EDITORIAL_CLASS_LISTING, CHANNELS_SERVICE_SOCIAL_FEED);
    posting_view_where_seed_channel(3u, EDITORIAL_CLASS_LISTING + 1u, CHANNELS_SERVICE_BOT);
    for (uint8_t num = 1u; num <= 3u; num++) {
        posting_view_where_seed_post(num, num, 3u, ans->event_id);
        posting_view_where_seed_pub(num, num, EDITORIAL_PUB_LIVE_STATE, NULL);
    }
}

static void posting_view_where_render(ctest_t *test, const editorial_posting_answered *ans) {
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, ans, NULL, 0), EVTEST_OK);
}

static void t_where_says_who_has_not_seen_the_post_yet(ctest_t *test) {
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_seed_unseen(test, &ans);
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text(" confirmed=0"), 2u);
    CHECK_EQ_U64(test, posting_view_where_count_text("state=live confirmed=0 note=in review by Google, not yet seen online"), 1u);
    CHECK_EQ_U64(test, posting_view_where_count_text("state=live confirmed=0 note=not yet seen online, look there"), 1u);
    for (uint32_t idx = 0; idx < 3u; idx++) pubs->records[idx].confirmed = 1u;
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text(" confirmed=1"), 2u);
    CHECK_EQ_U64(test, posting_view_where_count_text(" note="), 0u);
}

static bool posting_view_where_waiting_says(ctest_t *test, uint8_t action, const char *words) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1}, .address = {.system = 1, .slot = 1}},
                                      .action = action, .outcome = 1, .count = 16};
    posting_view_where_render(test, &ans);
    return strstr(posting_view_where_bench.rendered, words) != NULL;
}

static void t_waiting_counts_posts_that_nobody_has_seen_yet(ctest_t *test) {
    static const char both[] = "\nnot_seen_online count=2 in_review_by_google=1 action=none (";
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_seed_unseen(test, &ans);
    CHECK(test, posting_view_where_waiting_says(test, POSTING_TOOL_WAITING, both));
    CHECK_EQ_U64(test, posting_view_where_count_text("\npub "), 0u);
    CHECK(test, posting_view_where_waiting_says(test, POSTING_TOOL_WAITING_ALL, both));
    pubs->records[0].confirmed = 1u;
    CHECK(test, posting_view_where_waiting_says(test, POSTING_TOOL_WAITING_ALL, "\nnot_seen_online count=1 in_review_by_google=0 "));
    pubs->records[1].confirmed = 1u;
    CHECK(test, !posting_view_where_waiting_says(test, POSTING_TOOL_WAITING_ALL, "not_seen_online"));
}

static void posting_view_where_seed_word(ctest_t *test, uint32_t index, uint32_t person) {
    const publications_record *pub = &posting_view_bench_pubs()->records[index];
    editorial_pub_live live = {.live_utc = 1, .person = person, .channel = pub->channel, .actor = EDITORIAL_PUB_ACTOR_PERSON};
    const ev_head head = {.kind = EDITORIAL_PUB_LIVE, .len = sizeof live, .time_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(live.pub_id, pub->pub_id, EDITORIAL_ID_BYTES);
    posting_view_where_seed_gone(test, pub->pub_id, pub->channel, 12345);
    CHECK(test, pub_marks_fold(posting_view_bench_marks(), &head, &live));
}

static void t_the_word_of_a_person_says_who_and_when(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_seed_unseen(test, &ans);
    posting_view_where_seed_word(test, 0u, 7u);
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text(" note=a look did not find it, but person 7 saw it online, said on "), 1u);
    CHECK_EQ_U64(test, posting_view_where_count_text("in review by Google"), 0u);
    CHECK_EQ_U64(test, posting_view_where_count_text("note=not yet seen online"), 1u);
    CHECK(test, posting_view_where_waiting_says(test, POSTING_TOOL_WAITING, "\nnot_seen_online count=1 in_review_by_google=0 "));
    CHECK_EQ_U64(test, posting_view_where_count_text("\nseen_by_person post="), 1u);
    CHECK_EQ_U64(test, posting_view_where_count_text(" ch=1 action=none: a look did not find it, but person 7 saw it online, said on "), 1u);
    CHECK(test, posting_view_where_waiting_says(test, POSTING_TOOL_WAITING_ALL, "\nseen_by_person post="));
    CHECK_EQ_U64(test, posting_view_where_count_text("more="), 0u);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, !posting_view_where_waiting_says(test, POSTING_TOOL_WAITING, "seen_by_person"));
}

static void t_waiting_names_five_words_and_counts_the_rest(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_open(test, &ans, 54u);
    posting_view_where_seed_channel(1u, EDITORIAL_CLASS_LISTING, CHANNELS_SERVICE_BUSINESS);
    for (uint8_t num = 1u; num <= 7u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, ans.event_id);
        posting_view_where_seed_pub(num, 1u, EDITORIAL_PUB_LIVE_STATE, NULL);
        posting_view_where_seed_word(test, num - 1u, 7u);
    }
    CHECK(test, posting_view_where_waiting_says(test, POSTING_TOOL_WAITING_ALL, "\nseen_by_person more=2 action=none (show says who and when)\n"));
    CHECK_EQ_U64(test, posting_view_where_count_text("\nseen_by_person post="), 5u);
    CHECK(test, !posting_view_where_waiting_says(test, POSTING_TOOL_WAITING_ALL, "not_seen_online"));
}

static void t_a_post_of_an_event_that_is_over_is_not_looked_for(ctest_t *test) {
    editorial_posting_answered ans;
    posts_entry *entries = posting_view_bench_posts()->entries;
    posting_view_where_seed_unseen(test, &ans);
    for (uint32_t idx = 0; idx < 3u; idx++) {
        memset(entries[idx].event_id, 0, EDITORIAL_ID_BYTES);
        entries[idx].event_id[0] = 0x77u;
        entries[idx].event_start_utc = POSTING_VIEW_BENCH_BASE_US / 1000000 - 10 * 86400;
    }
    CHECK(test, !posting_view_where_waiting_says(test, POSTING_TOOL_WAITING, "not_seen_online"));
}

static void t_where_does_not_look_for_a_post_that_is_gone_or_not_live(ctest_t *test) {
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_seed_unseen(test, &ans);
    posting_view_where_seed_gone(test, pubs->records[0].pub_id, 1u, 12345);
    pubs->records[1].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text(" confirmed=0"), 2u);
    CHECK_EQ_U64(test, posting_view_where_count_text(" note="), 0u);
}

static void t_where_says_nothing_about_a_channel_that_is_run_by_hand(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_seed_unseen(test, &ans);
    posting_view_bench_content()->channels[0].desc.mode = EDITORIAL_MODE_DESK;
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text(" confirmed="), 1u);
    CHECK_EQ_U64(test, posting_view_where_count_text("in review by Google"), 0u);
}

static void t_where_still_looks_for_a_post_while_its_event_runs(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_seed_unseen(test, &ans);
    for (uint32_t idx = 0; idx < 3u; idx++) {
        posting_view_bench_posts()->entries[idx].event_start_utc = POSTING_VIEW_BENCH_BASE_US / 1000000 - 60;
    }
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text(" note="), 2u);
}

static void t_where_does_not_look_for_a_withdrawn_post(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_seed_unseen(test, &ans);
    posting_view_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text("in review by Google"), 0u);
    CHECK_EQ_U64(test, posting_view_where_count_text("note=not yet seen online"), 1u);
}

static void t_where_keeps_the_note_when_the_channel_is_switched_off(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_seed_unseen(test, &ans);
    posting_view_bench_content()->channels[0].desc.enabled = 0u;
    posting_view_where_render(test, &ans);
    CHECK_EQ_U64(test, posting_view_where_count_text("note=in review by Google"), 1u);
    CHECK_EQ_U64(test, posting_view_where_count_text("watch=unwatched"), 2u);
}

static void t_where_shows_wait_reasons_in_plain_words(ctest_t *test) {
    static const char *const reasons[5] = {"reason=manual channel", "reason=the channel gave no clear answer",
                                           "reason=login or challenge", "reason=auth failed",
                                           "reason=desk content"};
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_open(test, &ans, 51u);
    for (uint32_t num = 1u; num <= 5u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, ans.event_id);
        posting_view_where_seed_pub(num, 1u, 6u, NULL);
        pubs->records[num - 1u].reason = (uint8_t)num;
    }
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    for (uint32_t idx = 0; idx < 5u; idx++) {
        CHECK(test, strstr(posting_view_where_bench.rendered, reasons[idx]) != NULL);
    }
}

static void posting_view_where_seed_full(ctest_t *test, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    publications_book *pubs = posting_view_bench_pubs();
    for (uint32_t num = 1u; num <= 2048u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, event_id);
    }
    for (uint32_t num = 1u; num <= 4096u; num++) {
        posting_view_where_seed_pub(num, 1u, 6u, "https://post.example/full");
        memcpy(pubs->records[num - 1u].post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
        pubs->records[num - 1u].reason = 2u;
    }
    CHECK_EQ_U64(test, posting_view_bench_posts()->count, 2048u);
    CHECK_EQ_U64(test, pubs->count, 4096u);
}

static void t_where_stays_small_with_every_table_full(ctest_t *test) {
    editorial_posting_answered ans;
    const unsigned char *blob = NULL;
    uint32_t blob_len = 0;
    posting_view_where_open(test, &ans, 60u);
    posting_view_where_seed_full(test, ans.event_id);
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, posting_view_where_bench.rendered_len < 200u);
    CHECK(test, strstr(posting_view_where_bench.rendered, "where: ") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "list_blob: ") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "truncated=1") != NULL);
    CHECK_EQ_U64(test, posting_view_bench_count(&posting_view_where_bench, EDITORIAL_IO_BLOB_CLOSE), 1u);
    CHECK(test, posting_view_bench_blob(&posting_view_where_bench, &blob, &blob_len));
    CHECK(test, blob_len > 0u);
}

static void posting_view_where_seed_desk_stop(ctest_t *test, uint32_t post_num, uint8_t reason,
                                             int64_t stamp_us) {
    assist_desk_site_set site = {.site_id = 23u, .channel = 7u, .flags = 0u};
    assist_job_opened job = {.channel = 7u, .revision = 1u, .playbook_name_bytes = 1u};
    assist_job_reported report = {.channel = 7u, .result = 4u, .stop_reason = reason};
    uint8_t job_id[16], pub_id[16];
    ev_head head;
    posting_view_bench_id(job_id, 0x40u, post_num);
    posting_view_bench_id(pub_id, 0x30u, post_num);
    memcpy(job.job_id, job_id, 16);
    memcpy(job.pub_id, pub_id, 16);
    memcpy(job.post_id, posting_view_bench_posts()->entries[post_num - 1u].post_id, 16);
    job.playbook_name[0] = 'p';
    memset(&head, 0, sizeof head);
    head.kind = ASSIST_DESK_SITE_SET;
    head.len = sizeof site;
    head.time_us = stamp_us - 2000000;
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, &site));
    head.kind = ASSIST_JOB_OPENED;
    head.len = sizeof job;
    head.time_us = stamp_us - 1000000;
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, &job));
    memcpy(report.job_id, job_id, 16);
    memcpy(report.pub_id, pub_id, 16);
    head.kind = ASSIST_JOB_REPORTED;
    head.len = sizeof report;
    head.time_us = stamp_us;
    CHECK(test, posting_alerts_fold(posting_view_bench_alerts(), &head, &report));
}

static void t_where_shows_desk_stop_wait_with_reason(ctest_t *test) {
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    posting_view_where_open(test, &ans, 52u);
    posting_view_where_seed_post(1u, 7u, 3u, ans.event_id);
    posting_view_where_seed_post(2u, 7u, 3u, ans.event_id);
    posting_view_where_seed_pub(1u, 7u, 4u, NULL);
    posting_view_where_seed_pub(2u, 7u, 6u, NULL);
    pubs->records[1].reason = 4u;
    posting_view_where_seed_desk_stop(test, 1u, 4u, POSTING_VIEW_BENCH_BASE_US);
    posting_view_where_seed_desk_stop(test, 2u, 7u, POSTING_VIEW_BENCH_BASE_US + 1000000);
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(posting_view_where_bench.rendered, "state=failed") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "waits for a person reason=sign-in needed site=23") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "state=waits_person") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "reason=unexpected screen site=23") != NULL);
}

static bool posting_view_where_fold_closed(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                           const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason) {
    editorial_pub_follow_closed closed;
    ev_head head;
    memset(&closed, 0, sizeof closed);
    memset(&head, 0, sizeof head);
    memcpy(closed.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, post_id, EDITORIAL_ID_BYTES);
    closed.channel = 1u;
    closed.reason = reason;
    head.kind = EDITORIAL_PUB_FOLLOW_CLOSED;
    head.len = (uint32_t)sizeof closed;
    head.time_us = POSTING_VIEW_BENCH_BASE_US;
    return pub_follow_fold(posting_view_bench_follow(), &head, &closed);
}

static bool posting_view_where_fold_alert(const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                          const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    editorial_pub_follow_alert alert;
    ev_head head;
    memset(&alert, 0, sizeof alert);
    memset(&head, 0, sizeof head);
    memcpy(alert.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, post_id, EDITORIAL_ID_BYTES);
    memcpy(alert.event_id, post_id, EDITORIAL_ID_BYTES);
    alert.revision = 1u;
    alert.channel = 1u;
    alert.reason = EDITORIAL_FOLLOW_ALERT_CHANGED;
    head.kind = EDITORIAL_PUB_FOLLOW_ALERT;
    head.len = (uint32_t)sizeof alert;
    head.time_us = POSTING_VIEW_BENCH_BASE_US;
    return pub_follow_fold(posting_view_bench_follow(), &head, &alert);
}

static void t_where_a_withdrawn_or_replaced_post_is_not_looked_for(ctest_t *test) {
    static const uint8_t reasons[2] = {EDITORIAL_FOLLOW_CLOSED_SUPERSEDED, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    editorial_posting_answered ans;
    const publications_record *rec = &posting_view_bench_pubs()->records[0];
    for (uint32_t idx = 0; idx < 2u; idx++) {
        posting_view_where_seed_unseen(test, &ans);
        CHECK(test, posting_view_where_fold_closed(rec->pub_id, rec->post_id, reasons[idx]));
        posting_view_where_render(test, &ans);
        CHECK_EQ_U64(test, posting_view_where_count_text("in review by Google"), 0u);
        CHECK_EQ_U64(test, posting_view_where_count_text("note=not yet seen online"), 1u);
    }
}

static void t_where_shows_follow_mark_and_manual_action(ctest_t *test) {
    editorial_posting_answered ans;
    publications_book *pubs = posting_view_bench_pubs();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_view_where_open(test, &ans, 53u);
    for (uint32_t num = 1u; num <= 3u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, ans.event_id);
        posting_view_where_seed_pub(num, 1u, 3u, "https://post.example/follow");
        memcpy(pubs->records[num - 1u].post_id,
               posting_view_bench_posts()->entries[num - 1u].post_id, EDITORIAL_ID_BYTES);
    }
    memcpy(post_id, posting_view_bench_posts()->entries[0].post_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_view_where_fold_closed(pubs->records[0].pub_id, post_id,
                                               EDITORIAL_FOLLOW_CLOSED_SUPERSEDED));
    memcpy(post_id, posting_view_bench_posts()->entries[1].post_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_view_where_fold_closed(pubs->records[1].pub_id, post_id,
                                               EDITORIAL_FOLLOW_CLOSED_WITHDRAWN));
    memcpy(post_id, posting_view_bench_posts()->entries[2].post_id, EDITORIAL_ID_BYTES);
    CHECK(test, posting_view_where_fold_alert(pubs->records[2].pub_id, post_id));
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK(test, strstr(posting_view_where_bench.rendered, "superseded=1") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "state=withdrawn") != NULL);
    CHECK(test, strstr(posting_view_where_bench.rendered, "follow=manual_remove") != NULL);
}

static void posting_view_where_seed_route(const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    drafting_state *drafting = posting_view_bench_drafting();
    drafting_event *event = &drafting->events[0];
    drafting->channels[2] = (drafting_channel){.channel = 3u, .mode = 1u, .enabled = 1u, .used = 1u};
    drafting->routes[0] = (drafting_route){.route_id = 1u, .channel = 3u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                           .used = 1u, .lang = {'e', 'n'}};
    posting_view_bench_content()->places.routes[0] = drafting->routes[0];
    posting_view_bench_content()->places.forms[0] = (posting_route_form){.route_id = 1u, .channel = 3u, .enabled = 1u,
                                                                         .parts = EDITORIAL_FORM_PART_DATE};
    memcpy(event->event_id, event_id, EDITORIAL_ID_BYTES);
    memcpy(event->core.event_id, event_id, EDITORIAL_ID_BYTES);
    event->used = 1u;
    event->has_core = 1u;
    event->core.start_utc = 1800381600;
    event->core.brand = 1u;
    event->core.status = 1u;
}

static void t_where_says_why_there_is_no_draft(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    posting_content_state *content = posting_view_bench_content();
    editorial_posting_answered ans;
    posting_view_where_open(test, &ans, 70u);
    posting_view_where_seed_route(ans.event_id);
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_where_count_text("ch=3 lang=en post=none, no draft: the venue's time zone is not set\n"), 1u);
    memcpy(&content->zone, &zone, sizeof content->zone);
    content->has_zone = 1u;
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_where_count_text("no draft"), 0u);
    content->places.forms[0].text_max_chars = 5u;
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_where_count_text("no draft: its name and date do not fit the text limit\n"), 1u);
}

static void t_a_long_where_list_says_it_too(ctest_t *test) {
    editorial_posting_answered ans;
    posting_view_where_open(test, &ans, 71u);
    posting_view_where_seed_route(ans.event_id);
    for (uint32_t num = 1u; num <= 40u; num++) {
        posting_view_where_seed_post(num, 1u, 3u, ans.event_id);
        posting_view_where_seed_pub(num, 1u, 6u, NULL);
    }
    CHECK_EQ_I64(test, posting_view_bench_render(&posting_view_where_bench, &ans, NULL, 0), EVTEST_OK);
    CHECK_EQ_U64(test, posting_view_where_count_text("list_blob: "), 1u);
    CHECK_EQ_U64(test, posting_view_where_count_text("no draft: the venue's time zone is not set\n"), 1u);
}

CTEST_SUITE("posting_view_where",
            {"the_word_of_a_person_says_who_and_when", t_the_word_of_a_person_says_who_and_when},
            {"waiting_names_five_words_and_counts_the_rest", t_waiting_names_five_words_and_counts_the_rest},
            {"says_who_has_not_seen_the_post_yet", t_where_says_who_has_not_seen_the_post_yet},
            {"says_nothing_about_a_channel_that_is_run_by_hand", t_where_says_nothing_about_a_channel_that_is_run_by_hand},
            {"still_looks_for_a_post_while_its_event_runs", t_where_still_looks_for_a_post_while_its_event_runs},
            {"a_withdrawn_or_replaced_post_is_not_looked_for", t_where_a_withdrawn_or_replaced_post_is_not_looked_for},
            {"does_not_look_for_a_withdrawn_post", t_where_does_not_look_for_a_withdrawn_post},
            {"waiting_counts_posts_that_nobody_has_seen_yet", t_waiting_counts_posts_that_nobody_has_seen_yet},
            {"a_post_of_an_event_that_is_over_is_not_looked_for", t_a_post_of_an_event_that_is_over_is_not_looked_for},
            {"does_not_look_for_a_post_that_is_gone_or_not_live", t_where_does_not_look_for_a_post_that_is_gone_or_not_live},
            {"keeps_the_note_when_the_channel_is_switched_off", t_where_keeps_the_note_when_the_channel_is_switched_off},
            {"where_shows_gone_and_unwatched", t_where_shows_gone_and_unwatched},
            {"where_shows_wait_reasons_in_plain_words", t_where_shows_wait_reasons_in_plain_words},
            {"where_stays_small_with_every_table_full", t_where_stays_small_with_every_table_full},
            {"where_shows_desk_stop_wait_with_reason", t_where_shows_desk_stop_wait_with_reason},
            {"where_shows_follow_mark_and_manual_action", t_where_shows_follow_mark_and_manual_action},
            {"where_says_why_there_is_no_draft", t_where_says_why_there_is_no_draft},
            {"a_long_where_list_says_it_too", t_a_long_where_list_says_it_too})
