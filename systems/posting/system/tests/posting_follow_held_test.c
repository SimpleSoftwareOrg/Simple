#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/posting/system/tests/posting_bench_approval.h"

static posting_bench posting_follow_held_bench;
static unsigned char posting_follow_held_buf[4096];

static const char posting_follow_held_tg_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static evstep_rc posting_follow_held_route(uint8_t channel) {
    editorial_route_set req = {.route_id = 1u, .channel = channel, .brand = 1u, .kind_mask = 1u,
                               .enabled = 1u, .lang = {'e', 'n'}};
    return posting_bench_step(&posting_follow_held_bench, EDITORIAL_ROUTE_SET, &req, sizeof req);
}

static evstep_rc posting_follow_held_channel_set(uint8_t channel, uint8_t mode) {
    editorial_channel_set cset = {.channel = channel, .mode = mode, .enabled = 1u, .lang_count = 1u,
                                  .name_bytes = 4u};
    memcpy(posting_follow_held_buf, &cset, sizeof cset);
    memcpy(posting_follow_held_buf + sizeof cset, "site", 4u);
    return posting_bench_step(&posting_follow_held_bench, EDITORIAL_CHANNEL_SET, posting_follow_held_buf,
                              (uint32_t)sizeof cset + 4u);
}

static evstep_rc posting_follow_held_content(uint32_t num, const char *description) {
    calendar_event_content_set req;
    uint16_t bytes = 0;
    uint32_t total = 0;
    size_t len = strlen(description);
    memset(&req, 0, sizeof req);
    posting_bench_id(req.event_id, 0x20u, num);
    memcpy(&bytes, &len, sizeof bytes);
    req.description_en_bytes = bytes;
    memcpy(posting_follow_held_buf, &req, sizeof req);
    memcpy(posting_follow_held_buf + sizeof req, description, len);
    memcpy(&total, &(size_t){sizeof req + len}, sizeof total);
    return posting_bench_routed(&posting_follow_held_bench, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
                                posting_follow_held_buf, total);
}

static evstep_rc posting_follow_held_event(uint32_t num) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    posting_bench_id(event.event_id, 0x20u, num);
    event.start_utc = POSTING_BENCH_START_UTC + 7200;
    event.end_utc = POSTING_BENCH_START_UTC + 18000;
    event.brand = 1u;
    event.status = 1u;
    return posting_bench_routed(&posting_follow_held_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event,
                                sizeof event);
}

static evstep_rc posting_follow_held_approve(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    editorial_approve_wanted req;
    memset(&req, 0, sizeof req);
    memcpy(req.post_id, post_id, EDITORIAL_ID_BYTES);
    req.revision = revision;
    req.person = 9u;
    req.actor = 2u;
    if (!posting_bench_approval_hash(&posting_follow_held_bench, post_id, req.content_hash)) {
        return EVSTEP_ARG;
    }
    return posting_bench_approve_ex(&posting_follow_held_bench, &req);
}

static evstep_rc posting_follow_held_schedule(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision,
                                              uint8_t channel, int64_t due_utc) {
    editorial_schedule_wanted sched = {.due_utc = due_utc, .revision = revision, .channel = channel, .actor = 1u};
    memcpy(sched.post_id, post_id, EDITORIAL_ID_BYTES);
    return posting_bench_step(&posting_follow_held_bench, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
}

static evstep_rc posting_follow_held_set_rule(void) {
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    editorial_rule_week_batch rule = {.channel = 1u, .enabled = 1u};
    evstep_rc result = posting_bench_step(&posting_follow_held_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
    if (result != EVSTEP_DONE) return result;
    return posting_bench_step(&posting_follow_held_bench, EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule);
}

static const pub_follow_state *posting_follow_held_follow(void) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&posting_follow_held_bench.plan, 0, "editorial.pub_follow");
    return evplan_state(&posting_follow_held_bench.plan, 0, sel, &bytes);
}

static uint32_t posting_follow_held_alert_count(uint8_t kind, uint8_t reason) {
    const posting_alerts_state *alerts = posting_bench_alerts(&posting_follow_held_bench);
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active != 0 && record->kind == kind && record->reason == reason) found += 1u;
    }
    return found;
}

static void posting_follow_held_answer_tg(ctest_t *test) {
    e2e_answer_spec ans = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = posting_follow_held_tg_ok};
    CHECK_EQ_I64(test, e2e_answer_latest_go(&posting_follow_held_bench, &ans), EVSTEP_DONE);
}

static void posting_follow_held_open_telegram(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 3u};
    ev_started started = {.starts = 1u};
    CHECK(test, e2e_open(&posting_follow_held_bench));
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, EV_KIND_STARTED, &started, sizeof started),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&posting_follow_held_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_channel_set(1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&posting_follow_held_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&posting_follow_held_bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_route(1u), EVSTEP_DONE);
}

static void posting_follow_held_publish_initial(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, 1u);
    CHECK(test, drafting_post_id(event_id, 1u, (const char[2]){'e', 'n'}, post_id));
    CHECK_EQ_I64(test, posting_follow_held_content(1u, "First body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_event(1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_schedule(post_id, 1u, 1u, POSTING_BENCH_START_UTC + 50), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_follow_held_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_follow_held_bench, 1u), EVSTEP_DONE);
    posting_follow_held_answer_tg(test);
    e2e_drain_editorial(&posting_follow_held_bench, 3u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_held_bench, CHANNELS_OUTCALL_REQUEST), 1u);
}

static evstep_rc posting_follow_held_written_by_hand(uint32_t num) {
    static const char text[] = "Blocking weekly draft";
    editorial_draft_wanted draft = {.event_start_utc = POSTING_BENCH_START_UTC + 7200, .revision = 1u, .editor = 9u,
                                    .text_bytes = sizeof text - 1u, .channel = 1u, .brand = 1u, .lang = {'e', 'n'},
                                    .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    posting_bench_id(draft.post_id, 0x10u, num);
    posting_bench_id(draft.event_id, 0x20u, num);
    posting_approval_mark_no_event(draft.event_id);
    memcpy(posting_follow_held_buf, &draft, sizeof draft);
    memcpy(posting_follow_held_buf + sizeof draft, text, sizeof text - 1u);
    return posting_bench_step(&posting_follow_held_bench, EDITORIAL_DRAFT_WANTED, posting_follow_held_buf,
                              (uint32_t)(sizeof draft + sizeof text - 1u));
}

static void posting_follow_held_edit_prepare(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    CHECK_EQ_I64(test, posting_follow_held_written_by_hand(2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_set_rule(), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_content(1u, "Second body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 2u), EVSTEP_DONE);
}

static void posting_follow_held_edit_tick(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_follow_held_bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_follow_held_bench, 1u), EVSTEP_DONE);
}

static void posting_follow_held_until_the_call(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_follow_held_open_telegram(test);
    posting_follow_held_publish_initial(test, post_id);
    posting_follow_held_edit_prepare(test, post_id);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_held_bench, CHANNELS_OUTCALL_REQUEST), 1u);
}

static void posting_follow_held_expect(ctest_t *test, uint32_t requests, uint32_t operations) {
    posting_follow_held_edit_tick(test);
    e2e_drain_editorial(&posting_follow_held_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&posting_follow_held_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_held_bench, CHANNELS_OUTCALL_REQUEST), requests);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_held_bench, EDITORIAL_PUB_FOLLOW_OP), operations);
}

static void t_withdrawn_before_the_tick_is_deleted_not_edited(ctest_t *test) {
    editorial_note_wanted wanted = {.revision = 2u, .reason = EDITORIAL_WITHDRAW_PERSON, .person = 9u, .actor = 2u,
                                    .sender = 2u};
    posting_follow_held_until_the_call(test, wanted.post_id);
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, EDITORIAL_WITHDRAW_WANTED, &wanted, sizeof wanted),
                 EVSTEP_DONE);
    posting_follow_held_expect(test, 2u, 2u);
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "/deleteMessage"));
    CHECK(test, !e2e_area_has_request_text(&posting_follow_held_bench, "/editMessageText"));
}

static evstep_rc posting_follow_held_corrected(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    static const char text[] = "Third body";
    const posts_entry *post = posts_find(posting_bench_posts(&posting_follow_held_bench), post_id);
    editorial_draft_wanted edit = {.revision = 3u, .editor = 9u, .text_bytes = sizeof text - 1u, .channel = 1u, .brand = 1u,
                                   .lang = {'e', 'n'}, .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    editorial_stale_wanted stale = {.revision = 2u, .reason = EDITORIAL_STALE_EVENT_CHANGED, .actor = EDITORIAL_ORIGIN_SYSTEM};
    if (post == NULL) return EVSTEP_ARG;
    memcpy(stale.post_id, post_id, EDITORIAL_ID_BYTES);
    if (posting_bench_step(&posting_follow_held_bench, EDITORIAL_STALE_WANTED, &stale, sizeof stale) != EVSTEP_DONE) return EVSTEP_ARG;
    edit.event_start_utc = post->event_start_utc;
    memcpy(edit.post_id, post_id, EDITORIAL_ID_BYTES);
    memcpy(edit.event_id, post->event_id, EDITORIAL_ID_BYTES);
    memcpy(posting_follow_held_buf, &edit, sizeof edit);
    memcpy(posting_follow_held_buf + sizeof edit, text, sizeof text - 1u);
    return posting_bench_step(&posting_follow_held_bench, EDITORIAL_EDIT_WANTED, posting_follow_held_buf,
                              (uint32_t)(sizeof edit + sizeof text - 1u));
}

static void t_a_newer_approval_before_the_tick_is_the_only_edit(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_follow_held_until_the_call(test, post_id);
    CHECK_EQ_I64(test, posting_follow_held_corrected(post_id), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 3u), EVSTEP_DONE);
    posting_follow_held_expect(test, 2u, 2u);
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "Third body"));
    CHECK(test, !e2e_area_has_request_text(&posting_follow_held_bench, "Second body"));
}

static void t_a_restart_before_the_tick_sends_the_edit_once(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_follow_held_until_the_call(test, post_id);
    CHECK(test, posting_bench_restart(&posting_follow_held_bench));
    posting_follow_held_expect(test, 2u, 1u);
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "Second body"));
    CHECK(test, posting_bench_restart(&posting_follow_held_bench));
    e2e_drain_editorial(&posting_follow_held_bench, 3u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_held_bench, EDITORIAL_PUB_FOLLOW_OP), 1u);
}

static void t_scheduled_before_the_tick_goes_out_once(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_follow_held_until_the_call(test, post_id);
    CHECK_EQ_I64(test, posting_follow_held_schedule(post_id, 2u, 1u, POSTING_BENCH_START_UTC + 60), EVSTEP_DONE);
    posting_follow_held_expect(test, 2u, 1u);
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "/editMessageText"));
}

static void t_edit_goes_out_while_the_week_waits(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t old_pub[EDITORIAL_ID_BYTES];
    uint8_t new_pub[EDITORIAL_ID_BYTES];
    const pub_follow_mark *mark;
    const pub_follow_action *action;
    posting_follow_held_open_telegram(test);
    posting_follow_held_publish_initial(test, post_id);
    CHECK(test, publications_key(post_id, 1u, 1u, old_pub));
    posting_follow_held_edit_prepare(test, post_id);
    CHECK(test, publications_key(post_id, 2u, 1u, new_pub));
    posting_follow_held_edit_tick(test);
    posting_follow_held_answer_tg(test);
    e2e_drain_editorial(&posting_follow_held_bench, 4u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&posting_follow_held_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "/editMessageText"));
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "Second body"));
    mark = pub_follow_mark_for(posting_follow_held_follow(), old_pub, 1u);
    action = pub_follow_action_for(posting_follow_held_follow(), new_pub, 1u);
    CHECK(test, mark != NULL && mark->state == PUB_FOLLOW_MARK_SUPERSEDED);
    CHECK(test, action != NULL && action->status == PUB_FOLLOW_STATUS_APPLIED);
}

static void posting_follow_held_rhythm(ctest_t *test) {
    editorial_rule_cadence_set rhythm = {.max_per_day = 4u, .channel = 1u, .pref_hour = 9u};
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
}

static void posting_follow_held_waiting(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_follow_held_open_telegram(test);
    posting_follow_held_publish_initial(test, post_id);
    CHECK_EQ_I64(test, posting_follow_held_written_by_hand(2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_set_rule(), EVSTEP_DONE);
    posting_follow_held_rhythm(test);
    CHECK_EQ_I64(test, posting_follow_held_content(1u, "Second body"), EVSTEP_DONE);
}

static uint8_t posting_follow_held_state_of(const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *post = posts_find(posting_bench_posts(&posting_follow_held_bench), post_id);
    return post == NULL ? 0u : post->state;
}

static void t_a_waiting_correction_holds_no_other_post(ctest_t *test) {
    const posting_bench_call other = {.num = 2u, .rev = 1u, .person = 9u, .actor = 2u};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t other_id[EDITORIAL_ID_BYTES];
    posting_follow_held_waiting(test, post_id);
    posting_bench_id(other_id, 0x10u, 2u);
    CHECK_EQ_U64(test, posting_follow_held_state_of(post_id), EDITORIAL_POST_DRAFT);
    CHECK_EQ_I64(test, posting_bench_approve(&posting_follow_held_bench, &other), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&posting_follow_held_bench, EDITORIAL_POST_SCHEDULED), 1u);
    CHECK_EQ_U64(test, posting_follow_held_state_of(other_id), EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_U64(test, posting_follow_held_state_of(post_id), EDITORIAL_POST_DRAFT);
}

static void posting_follow_held_other_is(ctest_t *test, uint8_t state) {
    const posting_bench_call other = {.num = 2u, .rev = 1u, .person = 9u, .actor = 2u};
    uint8_t other_id[EDITORIAL_ID_BYTES];
    posting_bench_id(other_id, 0x10u, 2u);
    CHECK_EQ_I64(test, posting_bench_approve(&posting_follow_held_bench, &other), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_follow_held_state_of(other_id), state);
}

static void t_a_stale_correction_holds_no_other_post(ctest_t *test) {
    editorial_stale_wanted stale = {.revision = 2u, .reason = EDITORIAL_STALE_EVENT_CHANGED, .actor = EDITORIAL_ORIGIN_SYSTEM};
    posting_follow_held_waiting(test, stale.post_id);
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, EDITORIAL_STALE_WANTED, &stale, sizeof stale), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_follow_held_state_of(stale.post_id), EDITORIAL_POST_STALE_STATE);
    posting_follow_held_other_is(test, EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_a_new_text_that_cannot_go_out_holds_no_other_post(ctest_t *test) {
    const e2e_chan_spec no_edit = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = EDITORIAL_CHAN_CAN_DELETE};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_follow_held_waiting(test, post_id);
    CHECK_EQ_I64(test, e2e_set_channel(&posting_follow_held_bench, &no_edit), EVSTEP_DONE);
    posting_follow_held_other_is(test, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_follow_held_state_of(post_id), EDITORIAL_POST_APPROVED_STATE);
    posting_follow_held_expect(test, 1u, 0u);
}

static void t_a_correction_after_the_week_is_released_gets_no_time(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_follow_held_waiting(test, post_id);
    posting_follow_held_other_is(test, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&posting_follow_held_bench, EDITORIAL_POST_SCHEDULED), 0u);
    CHECK_EQ_U64(test, posting_follow_held_state_of(post_id), EDITORIAL_POST_APPROVED_STATE);
    posting_follow_held_expect(test, 2u, 1u);
}

static void t_a_correction_of_a_message_that_is_gone_is_not_held(ctest_t *test) {
    const e2e_answer_spec gone = {.status = 400u, .exchanged = 1u,
                                  .body = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to edit not found\"}"};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_follow_held_waiting(test, post_id);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 2u), EVSTEP_DONE);
    posting_follow_held_edit_tick(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&posting_follow_held_bench, &gone), EVSTEP_DONE);
    e2e_drain_editorial(&posting_follow_held_bench, 3u);
    posting_follow_held_other_is(test, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_U64(test, posting_follow_held_state_of(post_id), EDITORIAL_POST_APPROVED_STATE);
}

static void t_an_approved_correction_waits_for_no_other_post(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t other_id[EDITORIAL_ID_BYTES];
    posting_follow_held_waiting(test, post_id);
    posting_bench_id(other_id, 0x10u, 2u);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&posting_follow_held_bench, EDITORIAL_POST_SCHEDULED), 0u);
    CHECK_EQ_U64(test, posting_bench_count_kind(&posting_follow_held_bench, EDITORIAL_WEEK_BATCH_RELEASED), 0u);
    posting_follow_held_expect(test, 2u, 1u);
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "/editMessageText"));
    CHECK(test, e2e_area_has_request_text(&posting_follow_held_bench, "Second body"));
    CHECK_EQ_U64(test, posting_follow_held_state_of(other_id), EDITORIAL_POST_DRAFT);
}

static evstep_rc posting_follow_held_playbook(uint8_t channel) {
    assist_playbook_set playbook = {.channel = channel, .name_bytes = 8u};
    playbook.playbook_hash[0] = 0x5Au;
    memcpy(posting_follow_held_buf, &playbook, sizeof playbook);
    memcpy(posting_follow_held_buf + sizeof playbook, "desk_pub", 8u);
    return posting_bench_step(&posting_follow_held_bench, ASSIST_PLAYBOOK_SET, posting_follow_held_buf,
                              (uint32_t)sizeof playbook + 8u);
}

static void posting_follow_held_desk_report(ctest_t *test, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                            assist_job_reported *report, const char *url) {
    assist_job_claimed claim = {.lease_seq = 1u, .lease_end_utc = POSTING_BENCH_START_UTC + 1000, .worker_id = 77u};
    uint8_t job_id[ASSIST_ID_BYTES];
    CHECK(test, desk_jobs_job_key(pub_id, job_id));
    memcpy(claim.job_id, job_id, ASSIST_ID_BYTES);
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, ASSIST_JOB_CLAIMED, &claim, sizeof claim),
                 EVSTEP_DONE);
    e2e_drain_editorial(&posting_follow_held_bench, 2u);
    memcpy(report->job_id, job_id, ASSIST_ID_BYTES);
    memcpy(report->pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(posting_follow_held_buf, report, sizeof *report);
    if (report->url_bytes > 0) memcpy(posting_follow_held_buf + sizeof *report, url, report->url_bytes);
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, ASSIST_JOB_REPORTED, posting_follow_held_buf,
                                          (uint32_t)sizeof *report + report->url_bytes), EVSTEP_DONE);
    e2e_drain_editorial(&posting_follow_held_bench, 2u);
}

static void posting_follow_held_open_desk(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 7u, .mode = 3u, .outcome_class = 4u, .service = 0u, .flags = 0u};
    ev_started started = {.starts = 1u};
    assist_desk_site_set site = {.site_id = 23u, .channel = 7u, .flags = 0u};
    CHECK(test, e2e_open(&posting_follow_held_bench));
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, EV_KIND_STARTED, &started, sizeof started),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&posting_follow_held_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_channel_set(7u, 3u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_playbook(7u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&posting_follow_held_bench, ASSIST_DESK_SITE_SET, &site, sizeof site),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_route(7u), EVSTEP_DONE);
}

static void posting_follow_held_publish_desk(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    static const char desk_url[] = "https://desk.example.test/posts/1";
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *rec;
    assist_job_reported report = {.lease_seq = 1u, .worker_id = 77u, .url_bytes = 33u, .channel = 7u,
                                  .result = ASSIST_RESULT_LIVE, .stop_reason = 0u, .submitted = 1u};
    posting_bench_id(event_id, 0x20u, 30u);
    CHECK(test, drafting_post_id(event_id, 7u, (const char[2]){'e', 'n'}, post_id));
    CHECK_EQ_I64(test, posting_follow_held_content(30u, "Desk live body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_event(30u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_schedule(post_id, 1u, 7u, POSTING_BENCH_START_UTC + 50), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_follow_held_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_follow_held_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK(test, publications_key(post_id, 1u, 7u, pub_id));
    posting_follow_held_desk_report(test, pub_id, &report, desk_url);
    rec = publications_by_id(posting_bench_pubs(&posting_follow_held_bench), pub_id);
    CHECK(test, rec != NULL && rec->state == EDITORIAL_PUB_LIVE_STATE);
}

static void posting_follow_held_desk_stop(ctest_t *test, uint32_t num) {
    e2e_post_spec spec = {.num = num, .channel = 7u, .mode = 3u, .text = "Desk stop body",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    assist_job_reported report = {.lease_seq = 1u, .worker_id = 77u, .url_bytes = 0u, .channel = 7u,
                                  .result = ASSIST_RESULT_STOPPED, .stop_reason = ASSIST_STOP_SIGNIN,
                                  .submitted = 1u};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    CHECK_EQ_I64(test, e2e_schedule_to_due(&posting_follow_held_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&posting_follow_held_bench, ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    e2e_pub_id_of(num, 1u, 7u, pub_id);
    posting_follow_held_desk_report(test, pub_id, &report, NULL);
}

static void t_desk_site_needs_person_keeps_edit_alert_and_stop(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t old_pub[EDITORIAL_ID_BYTES];
    uint8_t new_pub[EDITORIAL_ID_BYTES];
    const pub_follow_action *action;
    const pub_follow_mark *mark;
    posting_follow_held_open_desk(test);
    posting_follow_held_publish_desk(test, post_id);
    posting_follow_held_desk_stop(test, 31u);
    CHECK_EQ_U64(test, posting_follow_held_alert_count(POSTING_ALERT_DESK_STOPPED, ASSIST_STOP_SIGNIN), 1u);
    CHECK(test, publications_key(post_id, 1u, 7u, old_pub));
    CHECK_EQ_I64(test, posting_follow_held_content(30u, "Desk edited body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_follow_held_approve(post_id, 2u), EVSTEP_DONE);
    e2e_drain_editorial(&posting_follow_held_bench, 3u);
    CHECK(test, publications_key(post_id, 2u, 7u, new_pub));
    action = pub_follow_action_for(posting_follow_held_follow(), old_pub, 7u);
    mark = pub_follow_mark_for(posting_follow_held_follow(), old_pub, 7u);
    CHECK(test, action != NULL && action->status == PUB_FOLLOW_STATUS_MANUAL);
    CHECK(test, mark == NULL);
    CHECK_EQ_U64(test, posting_follow_held_alert_count(POSTING_ALERT_PUB_ATTENTION,
                                                       EDITORIAL_FOLLOW_ALERT_CHANGED), 1u);
    CHECK_EQ_U64(test, posting_follow_held_alert_count(POSTING_ALERT_DESK_STOPPED, ASSIST_STOP_SIGNIN), 1u);
    CHECK(test, pub_follow_action_for(posting_follow_held_follow(), new_pub, 7u) == NULL);
}

CTEST_SUITE("posting_follow_held",
            {"a_waiting_correction_holds_no_other_post", t_a_waiting_correction_holds_no_other_post},
            {"a_stale_correction_holds_no_other_post", t_a_stale_correction_holds_no_other_post},
            {"a_correction_after_the_week_is_released_gets_no_time", t_a_correction_after_the_week_is_released_gets_no_time},
            {"a_new_text_that_cannot_go_out_holds_no_other_post", t_a_new_text_that_cannot_go_out_holds_no_other_post},
            {"a_correction_of_a_message_that_is_gone_is_not_held", t_a_correction_of_a_message_that_is_gone_is_not_held},
            {"an_approved_correction_waits_for_no_other_post", t_an_approved_correction_waits_for_no_other_post},
            {"edit_goes_out_while_the_week_waits", t_edit_goes_out_while_the_week_waits},
            {"withdrawn_before_the_tick_is_deleted_not_edited", t_withdrawn_before_the_tick_is_deleted_not_edited},
            {"a_newer_approval_before_the_tick_is_the_only_edit", t_a_newer_approval_before_the_tick_is_the_only_edit},
            {"a_restart_before_the_tick_sends_the_edit_once", t_a_restart_before_the_tick_sends_the_edit_once},
            {"scheduled_before_the_tick_goes_out_once", t_scheduled_before_the_tick_goes_out_once},
            {"desk_site_needs_person_keeps_edit_alert_and_stop", t_desk_site_needs_person_keeps_edit_alert_and_stop})
