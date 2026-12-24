#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_bench_approval.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { SETTLE_PERSON = 9, SETTLE_PUBLIC = 1, SETTLE_CANCELLED = 3 };

static posting_bench settle_bench;
static unsigned char settle_buf[4096];
static uint8_t settle_post[EDITORIAL_ID_BYTES];
static uint8_t settle_event[EDITORIAL_ID_BYTES];
static uint64_t settle_starts;

static const e2e_answer_spec settle_ok = {
    .status = 200u, .exchanged = 1u,
    .body = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}"};
static const e2e_answer_spec settle_lost = {.status = 502u, .exchanged = 1u, .body = "{\"bad\":true}"};

static void settle_put_content(ctest_t *test, const char *text) {
    calendar_event_content_set content = {0};
    uint16_t bytes = 0;
    uint32_t total = (uint32_t)(sizeof content + strlen(text));
    memcpy(&bytes, &(size_t){strlen(text)}, sizeof bytes);
    memcpy(content.event_id, settle_event, EDITORIAL_ID_BYTES);
    content.description_en_bytes = bytes;
    memcpy(settle_buf, &content, sizeof content);
    memcpy(settle_buf + sizeof content, text, bytes);
    CHECK_EQ_I64(test, posting_bench_routed(&settle_bench, POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, settle_buf, total),
                 EVSTEP_DONE);
}

static void settle_put_event(ctest_t *test, uint8_t status) {
    calendar_event_set event = {.start_utc = POSTING_BENCH_START_UTC + 7200, .end_utc = POSTING_BENCH_START_UTC + 18000,
                                .brand = 1u, .status = status};
    memcpy(event.event_id, settle_event, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, posting_bench_routed(&settle_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE);
}

static void settle_approve(ctest_t *test, uint32_t revision) {
    editorial_approve_wanted wanted = {.revision = revision, .person = SETTLE_PERSON, .actor = 2u};
    memcpy(wanted.post_id, settle_post, EDITORIAL_ID_BYTES);
    CHECK(test, posting_bench_approval_hash(&settle_bench, settle_post, wanted.content_hash));
    CHECK_EQ_I64(test, posting_bench_approve_ex(&settle_bench, &wanted), EVSTEP_DONE);
}

static void settle_open_channel(ctest_t *test) {
    editorial_channel_set channel = {.channel = 1u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 3u};
    editorial_route_set route = {.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u, .enabled = 1u, .lang = {'e', 'n'}};
    memcpy(settle_buf, &channel, sizeof channel);
    memcpy(settle_buf + sizeof channel, "one", 3u);
    CHECK_EQ_I64(test, posting_bench_step(&settle_bench, EDITORIAL_CHANNEL_SET, settle_buf, (uint32_t)sizeof channel + 3u),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&settle_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&settle_bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&settle_bench, EDITORIAL_ROUTE_SET, &route, sizeof route), EVSTEP_DONE);
}

static void settle_open(ctest_t *test) {
    e2e_chan_spec channel = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 3u};
    editorial_posting_editor_set editor = {.person = SETTLE_PERSON, .role = 2u};
    editorial_posting_approver_set approver = {.person = SETTLE_PERSON, .enabled = 1u};
    ev_started started = {.starts = 1u};
    settle_starts = 1u;
    CHECK(test, e2e_open(&settle_bench));
    CHECK_EQ_I64(test, posting_bench_step(&settle_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&settle_bench, &channel), EVSTEP_DONE);
    settle_open_channel(test);
    CHECK_EQ_I64(test, posting_bench_step(&settle_bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&settle_bench, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE);
}

static void settle_answer(ctest_t *test, const e2e_answer_spec *answer) {
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&settle_bench, answer), EVSTEP_DONE);
    e2e_drain_editorial(&settle_bench, 3u);
}

static void settle_publish(ctest_t *test, const e2e_answer_spec *answer) {
    editorial_schedule_wanted plan = {.due_utc = POSTING_BENCH_START_UTC + 50, .revision = 1u, .channel = 1u, .actor = 1u};
    settle_open(test);
    posting_bench_id(settle_event, 0x20u, 1u);
    CHECK(test, drafting_post_id(settle_event, 1u, (const char[2]){'e', 'n'}, settle_post));
    settle_put_content(test, "First body");
    settle_put_event(test, SETTLE_PUBLIC);
    settle_approve(test, 1u);
    memcpy(plan.post_id, settle_post, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, posting_bench_step(&settle_bench, EDITORIAL_SCHEDULE_WANTED, &plan, sizeof plan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(&settle_bench, EDITORIAL_CLOCK_TICK, 100u), EVSTEP_DONE);
    settle_answer(test, answer);
}

static uint32_t settle_requests(void) {
    return e2e_area_count_kind(&settle_bench, CHANNELS_OUTCALL_REQUEST);
}

static bool settle_holds(const posting_bench_record *record, const char *words) {
    size_t length = strlen(words);
    for (size_t place = CALL_REPLY_BYTES; place + length <= record->head.len; place++) {
        if (memcmp(record->payload + place, words, length) == 0) return true;
    }
    return false;
}

static bool settle_said(const char *words) {
    for (uint32_t index = 0; index < settle_bench.record_count; index++) {
        const posting_bench_record *record = &settle_bench.records[index];
        if (record->head.kind == EDITORIAL_CALL_REPLY && settle_holds(record, words)) return true;
    }
    return false;
}

static void settle_send(ctest_t *test, uint16_t tool, const char *args) {
    call_request request = {.ticket = {.conn = 9000u, .person = SETTLE_PERSON, .tool = tool, .caller = 1u}, .starts = settle_starts,
                            .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    memcpy(&request.args_bytes, &(uint32_t){(uint32_t)strlen(args)}, sizeof request.args_bytes);
    memcpy(settle_buf, &request, sizeof request);
    memcpy(settle_buf + sizeof request, args, strlen(args));
    CHECK_EQ_I64(test, posting_bench_routed(&settle_bench, POSTING_FOREIGN_CALL_REQUEST_7, settle_buf,
                                            (uint32_t)sizeof request + request.args_bytes), EVSTEP_DONE);
}

static void settle_call(ctest_t *test, uint16_t tool, const uint8_t subject[EDITORIAL_ID_BYTES], const char *more);

static bool settle_lists(ctest_t *test, uint16_t tool, const char *words) {
    const posting_bench_record *last = NULL;
    if (tool == POSTING_TOOL_SHOW) settle_call(test, tool, settle_post, "");
    else settle_send(test, tool, "{}");
    for (uint32_t index = 0; index < settle_bench.record_count; index++) {
        if (settle_bench.records[index].head.kind == EDITORIAL_CALL_REPLY) last = &settle_bench.records[index];
    }
    CHECK(test, last != NULL);
    return last != NULL && settle_holds(last, words);
}

static void settle_call(ctest_t *test, uint16_t tool, const uint8_t subject[EDITORIAL_ID_BYTES], const char *more) {
    static char args[160];
    int used = snprintf(args, sizeof args, "{\"%s\":\"", tool == POSTING_TOOL_RESOLVE ? "pub_id" : "post_id");
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        used += snprintf(args + used, sizeof args - (size_t)used, "%02x", (unsigned)subject[index]);
    }
    (void)snprintf(args + used, sizeof args - (size_t)used, "\"%s}", more);
    settle_send(test, tool, args);
}

static void settle_restart(ctest_t *test) {
    CHECK(test, posting_bench_restart(&settle_bench));
    settle_starts = 3u;
}

static uint32_t settle_alerts(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(&settle_bench);
    uint32_t found = 0;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0 && alerts->records[slot].kind == kind) found++;
    }
    return found;
}

static uint8_t settle_state(uint32_t revision, uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const publications_record *record;
    (void)publications_key(settle_post, revision, 1u, pub_id);
    record = publications_by_id(posting_bench_pubs(&settle_bench), pub_id);
    return record == NULL ? 0u : record->state;
}

static void settle_lose_edit(ctest_t *test, uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    settle_publish(test, &settle_ok);
    settle_put_content(test, "Second body");
    settle_approve(test, 2u);
    settle_answer(test, &settle_lost);
    CHECK_EQ_U64(test, settle_requests(), 2);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_WAIT), 1);
    CHECK_EQ_U64(test, settle_state(2u, pub_id), EDITORIAL_PUB_WAITS_PERSON_STATE);
}

static void settle_cancel_deletes(ctest_t *test) {
    settle_put_event(test, SETTLE_CANCELLED);
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 5u), EVSTEP_DONE);
    CHECK_EQ_U64(test, settle_requests(), 3);
    CHECK(test, e2e_area_has_request_text(&settle_bench, "deleteMessage"));
    CHECK(test, e2e_area_has_request_text(&settle_bench, "\"message_id\":42"));
}

static void t_settle_a_lost_edit_that_is_online(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_lose_edit(test, pub_id);
    settle_restart(test);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"send_again\"");
    CHECK(test, settle_said("Not sent again: this was a change of a message that is online"));
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"online\"");
    CHECK(test, settle_said("Noted: the changed text is online on "));
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_U64(test, settle_state(2u, pub_id), EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_WAIT), 0);
    CHECK_EQ_U64(test, settle_requests(), 2);
    settle_cancel_deletes(test);
}

static void t_settle_a_lost_edit_that_is_not_online(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_lose_edit(test, pub_id);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"not_online\"");
    CHECK(test, settle_said("Closed: the change did not arrive. The post still counts as online, with its old text. Nothing is sent. To send the new text"
                          " after all, call edit with it, then approve."));
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_U64(test, settle_state(2u, pub_id), EDITORIAL_PUB_FAILED_STATE);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_WAIT) + settle_alerts(POSTING_ALERT_POST_FAILED), 0);
    CHECK_EQ_U64(test, settle_requests(), 2);
    settle_cancel_deletes(test);
}

static void t_settle_a_lost_deletion_ends_with_the_word_of_a_person(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_ok);
    settle_call(test, POSTING_TOOL_WITHDRAW, settle_post, "");
    settle_answer(test, &settle_lost);
    CHECK_EQ_U64(test, settle_requests(), 2);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
    settle_restart(test);
    settle_call(test, POSTING_TOOL_WITHDRAW, settle_post, "");
    CHECK(test, settle_said("the old message may still be online"));
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_UNKNOWN_GAVE_UP), 1);
    (void)settle_state(1u, pub_id);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"not_online\"");
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_UNKNOWN_GAVE_UP), 0);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 5u), EVSTEP_DONE);
    CHECK_EQ_U64(test, settle_requests(), 2);
}

static void settle_two_answers(ctest_t *test, uint32_t first, uint32_t second, bool restart) {
    static const char *const outcomes[3] = {",\"outcome\":\"online\",\"message\":\"42\"", ",\"outcome\":\"send_again\"",
                                            ",\"outcome\":\"not_online\""};
    static const uint8_t states[3] = {EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_DUE_STATE, EDITORIAL_PUB_FAILED_STATE};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_lost);
    CHECK_EQ_U64(test, settle_state(1u, pub_id), EDITORIAL_PUB_WAITS_PERSON_STATE);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, outcomes[first]);
    CHECK_EQ_U64(test, settle_state(1u, pub_id), states[first]);
    if (restart) settle_restart(test);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, outcomes[second]);
    CHECK(test, settle_said("somebody settled it already"));
    CHECK_EQ_I64(test, e2e_tick_kind(&settle_bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 60u), EVSTEP_DONE);
    CHECK_EQ_U64(test, settle_requests(), first == 1u ? 2u : 1u);
}

static void t_settle_of_two_people_the_first_counts(ctest_t *test) {
    for (uint32_t index = 0; index < 18u; index++) settle_two_answers(test, index / 3u % 3u, index % 3u, index >= 9u);
}

static void t_settle_online_without_a_number_a_person_deletes_it(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_lost);
    (void)settle_state(1u, pub_id);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"online\"");
    CHECK(test, settle_said("Its number is not known, so Simple cannot change or delete it."));
    settle_put_event(test, SETTLE_CANCELLED);
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 5u), EVSTEP_DONE);
    CHECK_EQ_U64(test, settle_requests(), 1u);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_ATTENTION), 1u);
    settle_call(test, POSTING_TOOL_WITHDRAW, settle_post, "");
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_ATTENTION), 1u);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"not_online\"");
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_ATTENTION), 0u);
}

static void t_settle_an_edited_message_is_deleted_too(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_ok);
    settle_put_content(test, "Second body");
    settle_approve(test, 2u);
    settle_answer(test, &settle_ok);
    CHECK_EQ_U64(test, settle_state(2u, pub_id), EDITORIAL_PUB_LIVE_STATE);
    settle_cancel_deletes(test);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_PUB_ATTENTION), 0);
}

static void settle_again_with_switch_off(ctest_t *test, uint32_t wait_s) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_lost);
    (void)settle_state(1u, pub_id);
    CHECK_EQ_I64(test, e2e_set_switch(&settle_bench, 1u, 0u), EVSTEP_DONE);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"send_again\"");
    CHECK_EQ_U64(test, settle_state(1u, pub_id), EDITORIAL_PUB_DUE_STATE);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, wait_s), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&settle_bench, 1u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&settle_bench, 1u), EVSTEP_DONE);
    e2e_drain_editorial(&settle_bench, 3u);
}

static void t_settle_a_second_sending_ends_with_the_start(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_again_with_switch_off(test, 3600u);
    CHECK_EQ_U64(test, settle_requests(), 2u);
    settle_again_with_switch_off(test, 7200u);
    CHECK_EQ_U64(test, settle_requests(), 1u);
    CHECK_EQ_U64(test, settle_state(1u, pub_id), EDITORIAL_PUB_FAILED_STATE);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_POST_MISSED), 1u);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_POST_FAILED), 0u);
    CHECK(test, settle_lists(test, POSTING_TOOL_ALERTS, "the event has already begun"));
    CHECK(test, !settle_lists(test, POSTING_TOOL_ALERTS, "the channel was switched off"));
}

static void settle_move_event(ctest_t *test) {
    calendar_event_set event = {.start_utc = POSTING_BENCH_START_UTC + 10800, .end_utc = POSTING_BENCH_START_UTC + 18000,
                                .brand = 1u, .status = SETTLE_PUBLIC};
    memcpy(event.event_id, settle_event, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, posting_bench_routed(&settle_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVSTEP_DONE);
    e2e_drain_editorial(&settle_bench, 3u);
}

typedef struct settle_line {
    const char *words;
    uint16_t tool;
    bool is_there;
} settle_line;

static void settle_step(const uint8_t pub_id[EDITORIAL_ID_BYTES], char step[80]) {
    int used = snprintf(step, 80, " action=resolve pub_id=");
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        used += snprintf(step + used, 80u - (size_t)used, "%02x", (unsigned)pub_id[index]);
    }
}

static void t_settle_every_list_names_resolve_first(ctest_t *test) {
    static const settle_line LINES[] = {
        {"alert kind=approval_lost", POSTING_TOOL_ALERTS, true},
        {" do=first settle whether the post is online: see the alert with pub_id=", POSTING_TOOL_ALERTS, true},
        {" action=edit", POSTING_TOOL_ALERTS, false},
        {" action=approve", POSTING_TOOL_ALERTS, false},
        {" action=edit", POSTING_TOOL_WAITING, false},
        {" action=approve", POSTING_TOOL_WAITING, false},
        {" action=approve post_id", POSTING_TOOL_WAITING_ALL, false},
        {" action=show post_id", POSTING_TOOL_WAITING_ALL, false},
        {"call edit", POSTING_TOOL_SHOW, false},
        {"Settle that first: call resolve with pub_id=", POSTING_TOOL_SHOW, true}};
    char step[80];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_lost);
    settle_move_event(test);
    CHECK_EQ_U64(test, settle_state(1u, pub_id), EDITORIAL_PUB_WAITS_PERSON_STATE);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_APPROVAL_LOST), 1u);
    settle_step(pub_id, step);
    CHECK(test, settle_lists(test, POSTING_TOOL_WAITING, step));
    CHECK(test, settle_lists(test, POSTING_TOOL_WAITING_ALL, step));
    for (size_t index = 0; index < sizeof LINES / sizeof LINES[0]; index++) {
        CHECK_EQ_U64(test, settle_lists(test, LINES[index].tool, LINES[index].words), LINES[index].is_there);
    }
}

static void t_settle_a_lost_plan_ends_when_the_post_is_online(ctest_t *test) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    settle_publish(test, &settle_lost);
    settle_move_event(test);
    (void)settle_state(1u, pub_id);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_APPROVAL_LOST), 1u);
    settle_call(test, POSTING_TOOL_RESOLVE, pub_id, ",\"outcome\":\"online\",\"message\":\"42\"");
    e2e_drain_editorial(&settle_bench, 3u);
    CHECK_EQ_U64(test, settle_state(1u, pub_id), EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, settle_alerts(POSTING_ALERT_APPROVAL_LOST), 0u);
}

CTEST_SUITE("posting_resolve_system",
            {"every_list_names_resolve_first", t_settle_every_list_names_resolve_first},
            {"a_lost_plan_ends_when_the_post_is_online", t_settle_a_lost_plan_ends_when_the_post_is_online},
            {"a_second_sending_ends_with_the_start", t_settle_a_second_sending_ends_with_the_start},
            {"of_two_people_the_first_counts", t_settle_of_two_people_the_first_counts},
            {"online_without_a_number_a_person_deletes_it", t_settle_online_without_a_number_a_person_deletes_it},
            {"an_edited_message_is_deleted_too", t_settle_an_edited_message_is_deleted_too},
            {"a_lost_edit_that_is_online", t_settle_a_lost_edit_that_is_online},
            {"a_lost_edit_that_is_not_online", t_settle_a_lost_edit_that_is_not_online},
            {"a_lost_deletion_ends_with_the_word_of_a_person", t_settle_a_lost_deletion_ends_with_the_word_of_a_person})
