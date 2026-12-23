#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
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

static posting_bench follow_bench;
static unsigned char follow_buf[4096];

static const char follow_tg_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static evstep_rc follow_set_route(uint16_t route_id, uint8_t channel, uint8_t brand, const char lang[2]) {
    editorial_route_set req;
    memset(&req, 0, sizeof req);
    req.route_id = route_id;
    req.channel = channel;
    req.brand = brand;
    req.kind_mask = 1u;
    req.enabled = 1u;
    memcpy(req.lang, lang, 2);
    return posting_bench_step(&follow_bench, EDITORIAL_ROUTE_SET, &req, sizeof req);
}

static evstep_rc follow_put_content(uint32_t num, const char *description) {
    calendar_event_content_set req;
    uint16_t bytes = 0;
    uint32_t total = 0;
    size_t len = strlen(description);
    memset(&req, 0, sizeof req);
    posting_bench_id(req.event_id, 0x20u, num);
    memcpy(&bytes, &len, sizeof bytes);
    req.description_en_bytes = bytes;
    memcpy(follow_buf, &req, sizeof req);
    memcpy(follow_buf + sizeof req, description, len);
    memcpy(&total, &(size_t){sizeof req + len}, sizeof total);
    return posting_bench_routed(&follow_bench, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, follow_buf, total);
}

static evstep_rc follow_put_event_status(uint32_t num, uint8_t status) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    posting_bench_id(event.event_id, 0x20u, num);
    event.start_utc = POSTING_BENCH_START_UTC + 7200;
    event.end_utc = POSTING_BENCH_START_UTC + 18000;
    event.brand = 1u;
    event.status = status;
    event.kind = 0u;
    return posting_bench_routed(&follow_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static evstep_rc follow_put_event(uint32_t num) {
    return follow_put_event_status(num, 1u);
}

static evstep_rc follow_approve(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    editorial_approve_wanted req;
    memset(&req, 0, sizeof req);
    memcpy(req.post_id, post_id, EDITORIAL_ID_BYTES);
    req.revision = revision;
    req.person = 9u;
    req.actor = 2u;
    if (!posting_bench_approval_hash(&follow_bench, post_id, req.content_hash)) return EVSTEP_ARG;
    return posting_bench_approve_ex(&follow_bench, &req);
}

static evstep_rc follow_schedule(const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision, int64_t due_utc) {
    editorial_schedule_wanted sched = {.due_utc = due_utc, .revision = revision, .channel = 1u, .actor = 1u};
    memcpy(sched.post_id, post_id, EDITORIAL_ID_BYTES);
    return posting_bench_step(&follow_bench, EDITORIAL_SCHEDULE_WANTED, &sched, sizeof sched);
}

static evstep_rc follow_answer(const char *body) {
    e2e_answer_spec ans = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = body};
    return e2e_answer_latest_go(&follow_bench, &ans);
}

static void follow_setup_channel(ctest_t *test, uint16_t flags) {
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = flags};
    ev_started started = {.starts = 1u};
    CHECK(test, e2e_open(&follow_bench));
    CHECK_EQ_I64(test, posting_bench_step(&follow_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    editorial_channel_set cset;
    CHECK_EQ_I64(test, e2e_set_channel(&follow_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_plain_rule(&follow_bench, chan.channel, 0u), EVSTEP_DONE);
    memset(&cset, 0, sizeof cset);
    cset.channel = 1u; cset.mode = 1u; cset.enabled = 1u; cset.lang_count = 1u;
    cset.name_bytes = 3u; memcpy(follow_buf, &cset, sizeof cset);
    memcpy(follow_buf + sizeof cset, "one", 3u);
    CHECK_EQ_I64(test, posting_bench_step(&follow_bench, EDITORIAL_CHANNEL_SET, follow_buf,
                                          (uint32_t)sizeof cset + 3u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&follow_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&follow_bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_set_route(1u, 1u, 1u, "en"), EVSTEP_DONE);
    {
        editorial_posting_editor_set reader = {.person = 10u, .role = 1u};
        editorial_posting_editor_set editor = {.person = 20u, .role = 2u};
        CHECK_EQ_I64(test, posting_bench_step(&follow_bench, EDITORIAL_POSTING_EDITOR_SET, &reader,
                                              sizeof reader), EVSTEP_DONE);
        CHECK_EQ_I64(test, posting_bench_step(&follow_bench, EDITORIAL_POSTING_EDITOR_SET, &editor,
                                              sizeof editor), EVSTEP_DONE);
    }
}

static void follow_publish_initial(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, 1u);
    CHECK(test, drafting_post_id(event_id, 1u, (const char[2]){'e', 'n'}, post_id));
    CHECK_EQ_I64(test, follow_put_content(1u, "First body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_put_event(1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_approve(post_id, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_schedule(post_id, 1u, POSTING_BENCH_START_UTC + 50), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&follow_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_answer(follow_tg_ok), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
}

static bool follow_records_contain(const char *needle);
static void follow_where(ctest_t *test, const uint8_t event_id[EDITORIAL_ID_BYTES]);

static void follow_check_where_texts(ctest_t *test, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    follow_where(test, event_id);
    CHECK(test, follow_records_contain("where:"));
    CHECK(test, follow_records_contain("state=live"));
    CHECK(test, follow_records_contain("pub="));
    CHECK(test, follow_records_contain("superseded=1"));
    CHECK(test, follow_records_contain("follow=edit_applied"));
}

static void follow_change_to_rev2(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *edited;
    CHECK_EQ_I64(test, follow_put_content(1u, "Second body"), EVSTEP_DONE);
    edited = posts_find(posting_bench_posts(&follow_bench), post_id);
    CHECK(test, edited != NULL);
    if (edited != NULL) CHECK_EQ_U64(test, edited->revision, 2u);
    CHECK_EQ_U64(test, edited != NULL ? edited->state : 0u, EDITORIAL_POST_DRAFT);
    CHECK_EQ_I64(test, follow_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&follow_bench, "/editMessageText"));
    CHECK(test, e2e_area_has_request_text(&follow_bench, "Second body"));
}

static void follow_check_live_where(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                    const uint8_t pub2[EDITORIAL_ID_BYTES]) {
    const publications_record *record = publications_by_id(posting_bench_pubs(&follow_bench), pub2);
    uint8_t event_id[EDITORIAL_ID_BYTES];
    CHECK(test, record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE);
    posting_bench_id(event_id, 0x20u, 1u);
    follow_check_where_texts(test, event_id);
    (void)post_id;
}

static void t_live_change_approval_edits(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES], pub1[EDITORIAL_ID_BYTES], pub2[EDITORIAL_ID_BYTES];
    const publications_record *record;
    follow_setup_channel(test, 3u);
    follow_publish_initial(test, post_id);
    (void)publications_key(post_id, 1u, 1u, pub1);
    record = publications_by_id(posting_bench_pubs(&follow_bench), pub1);
    CHECK(test, record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE);
    follow_change_to_rev2(test, post_id);
    CHECK_EQ_I64(test, follow_answer(follow_tg_ok), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    (void)publications_key(post_id, 2u, 1u, pub2);
    follow_check_live_where(test, post_id, pub2);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
}

static void t_edit_after_a_move_is_written_for_the_new_time(ctest_t *test) {
    calendar_event_set moved = {.start_utc = POSTING_BENCH_START_UTC + 9000, .end_utc = POSTING_BENCH_START_UTC + 18000,
                                .brand = 1, .status = 1};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *edited;
    follow_setup_channel(test, 3u);
    follow_publish_initial(test, post_id);
    posting_bench_id(moved.event_id, 0x20u, 1u);
    CHECK_EQ_I64(test, posting_bench_routed(&follow_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &moved, sizeof moved),
                 EVSTEP_DONE);
    edited = posts_find(posting_bench_posts(&follow_bench), post_id);
    CHECK(test, edited != NULL);
    if (edited == NULL) return;
    CHECK_EQ_U64(test, edited->revision, 2);
    CHECK_EQ_I64(test, edited->event_start_utc, POSTING_BENCH_START_UTC + 9000);
}

static bool follow_records_contain(const char *needle) {
    size_t len = strlen(needle);
    for (uint32_t idx = 0; idx < follow_bench.record_count; idx++) {
        const posting_bench_record *record = &follow_bench.records[idx];
        const unsigned char *bytes;
        uint32_t count;
        if (record->head.kind != EDITORIAL_CALL_REPLY || record->head.len < CALL_REPLY_BYTES) continue;
        bytes = record->payload + CALL_REPLY_BYTES;
        count = record->head.len - CALL_REPLY_BYTES;
        for (uint32_t pos = 0; pos + len <= count; pos++) {
            if (memcmp(bytes + pos, needle, len) == 0) return true;
        }
    }
    return false;
}

static void follow_hex(const uint8_t identifier[EDITORIAL_ID_BYTES], char hex[33]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        hex[index * 2u] = digits[(identifier[index] >> 4) & 0x0Fu];
        hex[index * 2u + 1u] = digits[identifier[index] & 0x0Fu];
    }
    hex[32] = '\0';
}

static void follow_call_tool(ctest_t *test, uint16_t tool, uint32_t person, const char *args) {
    call_request request;
    size_t args_len = strlen(args);
    uint32_t total = (uint32_t)sizeof request + (uint32_t)args_len;
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = person, .tool = tool, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(follow_buf, &request, sizeof request);
    memcpy(follow_buf + sizeof request, args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&follow_bench, POSTING_FOREIGN_CALL_REQUEST_7, follow_buf,
                                            total), EVSTEP_DONE);
}

static void follow_where(ctest_t *test, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    call_request request;
    char hex[33];
    char args[80];
    static const char digits[] = "0123456789abcdef";
    size_t args_len;
    uint32_t total = 0;
    for (uint32_t idx = 0; idx < EDITORIAL_ID_BYTES; idx++) {
        hex[idx * 2u] = digits[(event_id[idx] >> 4) & 0x0Fu];
        hex[idx * 2u + 1u] = digits[event_id[idx] & 0x0Fu];
    }
    hex[32] = '\0';
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", hex);
    args_len = strlen(args);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = 10u, .tool = POSTING_TOOL_WHERE, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(follow_buf, &request, sizeof request);
    memcpy(follow_buf + sizeof request, args, args_len);
    total = (uint32_t)sizeof request + (uint32_t)args_len;
    CHECK_EQ_I64(test, posting_bench_routed(&follow_bench, POSTING_FOREIGN_CALL_REQUEST_7, follow_buf,
                                            total), EVSTEP_DONE);
}

static const pub_follow_state *follow_state(void) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&follow_bench.plan, 0, "editorial.pub_follow");
    return evplan_state(&follow_bench.plan, 0, sel, &bytes);
}

static const posting_alerts_state *follow_alerts(void) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&follow_bench.plan, 0, "editorial.posting_alerts");
    return evplan_state(&follow_bench.plan, 0, sel, &bytes);
}

static uint32_t follow_alert_count(uint8_t kind, uint8_t reason) {
    const posting_alerts_state *alerts = follow_alerts();
    uint32_t found = 0;
    if (alerts == NULL) return 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active != 0 && record->kind == kind && record->reason == reason) found += 1u;
    }
    return found;
}

static void t_story_change_alerts_without_follow_edit(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    follow_setup_channel(test, 3u);
    CHECK_EQ_I64(test, e2e_set_route_story(&follow_bench, 1u, 1u, 1u), EVSTEP_DONE);
    follow_publish_initial(test, post_id);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK_EQ_I64(test, follow_put_content(1u, "Changed story body"), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, EDITORIAL_PUB_ATTENTION_NEEDED), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, follow_alert_count(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT), 1u);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 1u);
}

static void t_edit_unsupported_alerts_and_publishes_new(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub1[EDITORIAL_ID_BYTES];
    uint8_t pub2[EDITORIAL_ID_BYTES];
    const publications_record *record;
    follow_setup_channel(test, 0u);
    follow_publish_initial(test, post_id);
    (void)publications_key(post_id, 1u, 1u, pub1);
    CHECK_EQ_I64(test, follow_put_content(1u, "Second body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 1u);
    CHECK_EQ_U64(test, follow_alert_count(POSTING_ALERT_PUB_ATTENTION, 1u), 1u);
    CHECK_EQ_I64(test, follow_schedule(post_id, 2u, POSTING_BENCH_START_UTC + 60), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&follow_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&follow_bench, "Second body"));
    CHECK_EQ_I64(test, follow_answer(follow_tg_ok), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    (void)publications_key(post_id, 2u, 1u, pub2);
    record = publications_by_id(posting_bench_pubs(&follow_bench), pub2);
    CHECK(test, record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE);
    record = publications_by_id(posting_bench_pubs(&follow_bench), pub1);
    CHECK(test, record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, follow_state() != NULL);
}

static void follow_check_cancelled_where(ctest_t *test) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, 1u);
    follow_where(test, event_id);
    CHECK(test, follow_records_contain("where:"));
    CHECK(test, !follow_records_contain("Refused"));
    CHECK(test, !follow_records_contain("Failed"));
    CHECK(test, follow_bench.record_count > 0u);
    CHECK(test, follow_records_contain("ch=1"));
    CHECK(test, follow_records_contain("state=withdrawn"));
}

static void follow_check_cancelled_state(ctest_t *test, const uint8_t pub1[EDITORIAL_ID_BYTES]) {
    const publications_record *record = publications_by_id(posting_bench_pubs(&follow_bench), pub1);
    const pub_follow_mark *mark = pub_follow_mark_for(follow_state(), pub1, 1u);
    CHECK(test, record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE);
    CHECK(test, mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    follow_check_cancelled_where(test);
}

static void t_cancel_deletes_live_and_404_is_success(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES], pub1[EDITORIAL_ID_BYTES];
    e2e_answer_spec gone = {.status = 404u, .outcome = 1u, .exchanged = 1u,
                             .body = "{\"ok\":false,\"error_code\":400,\"description\":\"gone\"}"};
    follow_setup_channel(test, 3u);
    follow_publish_initial(test, post_id);
    (void)publications_key(post_id, 1u, 1u, pub1);
    CHECK_EQ_I64(test, follow_put_event_status(1u, 3u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_WANT), 2u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&follow_bench, "deleteMessage"));
    CHECK_EQ_I64(test, e2e_answer_latest_go(&follow_bench, &gone), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    follow_check_cancelled_state(test, pub1);
}

static void t_cancel_without_delete_alerts(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub1[EDITORIAL_ID_BYTES];
    char hex[33];
    char args[80];
    follow_setup_channel(test, 1u);
    follow_publish_initial(test, post_id);
    (void)publications_key(post_id, 1u, 1u, pub1);
    CHECK_EQ_I64(test, follow_put_event_status(1u, 3u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_WANT), 1u);
    CHECK_EQ_U64(test, follow_alert_count(POSTING_ALERT_PUB_ATTENTION, 3u), 1u);
    CHECK(test, pub_follow_mark_for(follow_state(), pub1, 1u) == NULL);
    follow_hex(post_id, hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", hex);
    follow_call_tool(test, POSTING_TOOL_WITHDRAW, 20u, args);
    CHECK(test, follow_records_contain("Withdrawn post "));
    CHECK_EQ_U64(test, follow_alert_count(POSTING_ALERT_PUB_ATTENTION, 3u), 0u);
}

static void t_person_withdraw_deletes_live_with_can_delete(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub1[EDITORIAL_ID_BYTES];
    char hex[33];
    char args[80];
    const pub_follow_mark *mark;
    e2e_answer_spec deleted = {.status = 200u, .outcome = 0u, .exchanged = 1u,
                               .body = "{\"ok\":true,\"result\":true}"};
    follow_setup_channel(test, 3u);
    follow_publish_initial(test, post_id);
    (void)publications_key(post_id, 1u, 1u, pub1);
    follow_hex(post_id, hex);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", hex);
    follow_call_tool(test, POSTING_TOOL_WITHDRAW, 20u, args);
    CHECK(test, follow_records_contain("Withdrawn post "));
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&follow_bench, "deleteMessage"));
    CHECK_EQ_I64(test, e2e_answer_latest_go(&follow_bench, &deleted), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    mark = pub_follow_mark_for(follow_state(), pub1, 1u);
    CHECK(test, mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN);
    {
        const pub_follow_action *action = pub_follow_action_for(follow_state(), pub1, 1u);
        CHECK(test, action != NULL && action->status == PUB_FOLLOW_STATUS_WITHDRAWN);
    }
}

static void t_edit_unknown_not_repeated(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub1[EDITORIAL_ID_BYTES];
    uint8_t pub2[EDITORIAL_ID_BYTES];
    const pub_follow_action *action;
    e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    follow_setup_channel(test, 3u);
    follow_publish_initial(test, post_id);
    (void)publications_key(post_id, 1u, 1u, pub1);
    CHECK_EQ_I64(test, follow_put_content(1u, "Second body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&follow_bench, &lost), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    (void)publications_key(post_id, 2u, 1u, pub2);
    action = pub_follow_action_for(follow_state(), pub2, 1u);
    CHECK(test, action != NULL && action->status == PUB_FOLLOW_STATUS_UNKNOWN);
    CHECK_EQ_U64(test, action != NULL ? action->operation : 0u, CHANNELS_OP_EDIT);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 600u), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_WANT), 2u);
}


static pub_follow_state follow_saved_state;

static void follow_begin_edit_unknown(ctest_t *test, uint8_t post_id[EDITORIAL_ID_BYTES]) {
    e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    follow_setup_channel(test, 3u);
    follow_publish_initial(test, post_id);
    CHECK_EQ_I64(test, follow_put_content(1u, "Second body"), EVSTEP_DONE);
    CHECK_EQ_I64(test, follow_approve(post_id, 2u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&follow_bench, &lost), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
}

static void follow_check_edit_unknown(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t pub2[EDITORIAL_ID_BYTES];
    const pub_follow_action *action;
    (void)publications_key(post_id, 2u, 1u, pub2);
    action = pub_follow_action_for(follow_state(), pub2, 1u);
    CHECK_EQ_U64(test, action != NULL && action->status == PUB_FOLLOW_STATUS_UNKNOWN, 1u);
    CHECK_EQ_U64(test, action != NULL ? action->operation : 0u, CHANNELS_OP_EDIT);
}

static void t_edit_unknown_survives_restart(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    follow_begin_edit_unknown(test, post_id);
    follow_check_edit_unknown(test, post_id);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    follow_saved_state = *follow_state();
    CHECK(test, posting_bench_restart(&follow_bench));
    CHECK_EQ_MEM(test, follow_state(), sizeof(pub_follow_state), &follow_saved_state, sizeof(pub_follow_state));
    CHECK_EQ_I64(test, e2e_tick_channels(&follow_bench, 600u), EVSTEP_DONE);
    e2e_drain_editorial(&follow_bench, 3u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&follow_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    follow_check_edit_unknown(test, post_id);
}

CTEST_SUITE("posting_follow",
            {"live_change_approval_edits", t_live_change_approval_edits},
            {"edit_after_a_move_is_written_for_the_new_time", t_edit_after_a_move_is_written_for_the_new_time},
            {"story_change_alerts_without_follow_edit", t_story_change_alerts_without_follow_edit},
            {"edit_unsupported_alerts_and_publishes_new", t_edit_unsupported_alerts_and_publishes_new},
            {"cancel_deletes_live_and_404_is_success", t_cancel_deletes_live_and_404_is_success},
            {"cancel_without_delete_alerts", t_cancel_without_delete_alerts},
            {"person_withdraw_deletes_live_with_can_delete", t_person_withdraw_deletes_live_with_can_delete},
            {"edit_unknown_not_repeated", t_edit_unknown_not_repeated},
            {"edit_unknown_survives_restart", t_edit_unknown_survives_restart})
