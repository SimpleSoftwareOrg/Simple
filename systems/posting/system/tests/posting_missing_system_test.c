#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    MISSING_SYS_GOOGLE = 3,
    MISSING_SYS_CAN_BOTH = 3,
    MISSING_SYS_SOON = POSTING_BENCH_START_UTC + 50,
    MISSING_SYS_WATCH_S = 900,
    MISSING_SYS_REPEAT_S = 21600,
    MISSING_SYS_FIRST_S = 601,
    MISSING_SYS_VIEWER = 10
};

static const char MISSING_SYS_LIVE_BODY[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}";
static const char MISSING_SYS_ONLINE_APPROVE[] =
    "Noted, on the word of person 20: the message is online. "
    "Simple has changed nothing on the channel. "
    "If a later look does not find the message either, the alert comes back. "
    "The new text can be approved again.\n";
static const char MISSING_SYS_ONLINE_EDIT[] =
    "Noted, on the word of person 20: the message is online. "
    "Simple has changed nothing on the channel. "
    "If a later look does not find the message either, the alert comes back. "
    "The new text needs edit and approve.\n";
static const char MISSING_SYS_CLOSED[] =
    "Nothing changed: the service itself says that it has no such post, and Simple has closed it. "
    "If you see the message on the channel all the same, delete it there by hand before a new post goes out.\n";
static const char MISSING_SYS_LOOK_CLOSED[] =
    "look first: the service says that it no longer has the message, and Simple has closed it; "
    "the new text goes out as a new post; "
    "if you see the message on the channel all the same, delete it there by hand before you approve";
static const char MISSING_SYS_KNOWN[] =
    "Refused: a changed message keeps its number, and this is not the one Simple knows. Leave message and url out.";

static unsigned char missing_sys_req_buf[512];
static uint8_t missing_sys_pub_id[EDITORIAL_ID_BYTES];
static char missing_sys_pub_hex[33];
static char missing_sys_args[256];
static char missing_sys_expect[512];
static char missing_sys_post_hex[33];
static char missing_sys_digits[ROWS_DIGITS_BYTES];
static char missing_sys_note_buf[320];
static pub_marks_state missing_sys_marks;
static unsigned char missing_sys_live_buf[EDITORIAL_PUB_LIVE_BYTES + 8];
static char missing_sys_viewer_reply[512];
static char missing_sys_show_before[4096];
static char missing_sys_wait_before[4096];
static char missing_sys_alerts_before[4096];
static pub_marks_state missing_sys_marks_before;
static chan_watch_book missing_sys_watch_before;

static bool missing_sys_read_viewer_error(void) {
    const posting_bench_record *record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t text;
    missing_sys_viewer_reply[0] = '\0';
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, missing_sys_viewer_reply, sizeof missing_sys_viewer_reply - 1u)) return false;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) {
        return false;
    }
    missing_sys_viewer_reply[text.len] = '\0';
    return reply.is_error != 0u;
}

static void missing_sys_hex(const uint8_t bytes[EDITORIAL_ID_BYTES], char out[33]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[32] = '\0';
}

static void missing_sys_call_as(ctest_t *test, uint16_t tool, uint32_t person, const char *args) {
    call_request req;
    size_t args_len = strlen(args);
    memset(&req, 0, sizeof req);
    req.ticket = (call_ticket){.conn = 9100u, .person = person, .tool = tool, .caller = 1u};
    req.starts = 1u;
    req.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    req.args_bytes = (uint32_t)args_len;
    memcpy(missing_sys_req_buf, &req, sizeof req);
    memcpy(missing_sys_req_buf + sizeof req, args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7,
                                            missing_sys_req_buf, (uint32_t)(sizeof req + args_len)),
                 EVSTEP_DONE);
}

static bool missing_sys_resolve(ctest_t *test, const char *more) {
    (void)snprintf(missing_sys_args, sizeof missing_sys_args, "{\"pub_id\":\"%s\"%s}", missing_sys_pub_hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, missing_sys_args);
}

static void missing_sys_watch(ctest_t *test, uint32_t step_s, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    uint32_t looks = approval_kit_count(CHANNELS_WATCH_STARTED);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), step_s), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), looks + 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void missing_sys_setup_live(ctest_t *test) {
    approval_kit_open(test, MISSING_SYS_GOOGLE, MISSING_SYS_CAN_BOTH);
    approval_kit_schedule(test, MISSING_SYS_GOOGLE, MISSING_SYS_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, MISSING_SYS_LIVE_BODY);
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, MISSING_SYS_GOOGLE, missing_sys_pub_id));
    missing_sys_hex(missing_sys_pub_id, missing_sys_pub_hex);
}

static void missing_sys_miss_twice(ctest_t *test) {
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 404u, "{}");
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 404u, "{}");
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 503u, "{}");
}

static uint32_t missing_sys_alert_count(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(approval_kit_bench());
    uint32_t total = 0u;
    if (alerts == NULL) return 0u;
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0u && alerts->records[slot].kind == kind) total += 1u;
    }
    return total;
}

static uint32_t missing_sys_count_op(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0u;
    uint32_t total = 0u;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        outcall_want want;
        if (rec.head.kind == CHANNELS_OUTCALL_WANT && rec.head.len >= sizeof want) {
            memcpy(&want, rec.payload, sizeof want);
            if (want.operation == operation) total += 1u;
        }
        offset += rec.size;
    }
    return total;
}

static uint32_t missing_sys_send_or_edit_count(void) {
    return missing_sys_count_op(CHANNELS_OP_SEND) + missing_sys_count_op(CHANNELS_OP_EDIT);
}

static const publications_record *missing_sys_pub(void) {
    return publications_by_id(posting_bench_pubs(approval_kit_bench()), missing_sys_pub_id);
}

static void missing_sys_check_show_before(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("To correct it, first say whether the message is there: see look first above."));
    CHECK(test, !approval_kit_says("To correct it, approve this new text."));
    (void)snprintf(missing_sys_expect, sizeof missing_sys_expect,
                   "if it is there, call resolve with pub_id=%s and outcome online", missing_sys_pub_hex);
    CHECK(test, approval_kit_says(missing_sys_expect));
}

static void t_missing_sys_resolve_online_approve_and_send(ctest_t *test) {
    int64_t old_live;
    uint32_t live_events;
    uint32_t calls;
    missing_sys_setup_live(test);
    old_live = missing_sys_pub()->live_utc;
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New text after miss\""));
    missing_sys_miss_twice(test);
    missing_sys_check_show_before(test);
    live_events = approval_kit_count(EDITORIAL_PUB_LIVE);
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_STR(test, approval_kit_reply(), MISSING_SYS_ONLINE_APPROVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), live_events + 1u);
    CHECK_EQ_I64(test, missing_sys_pub()->live_utc, old_live);
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 0u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("action=approve") && !approval_kit_says("look first"));
    CHECK(test, approval_kit_approve(test));
    calls = approval_kit_calls();
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_calls() > calls);
}

static void t_missing_sys_number_check_and_stale_wording(ctest_t *test) {
    missing_sys_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Stale candidate\""));
    missing_sys_miss_twice(test);
    CHECK(test, !missing_sys_resolve(test, ",\"outcome\":\"online\",\"message\":\"other99\""));
    CHECK(test, approval_kit_says(MISSING_SYS_KNOWN));
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), MISSING_SYS_GOOGLE, 0u), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\",\"message\":\"live41\""));
    CHECK_EQ_STR(test, approval_kit_reply(), MISSING_SYS_ONLINE_EDIT);
    CHECK_EQ_U64(test, missing_sys_pub()->remote_id_bytes, 6u);
}

static void t_missing_sys_watch_restarts_and_second_word(ctest_t *test) {
    missing_sys_setup_live(test);
    approval_kit_event(test, POSTING_BENCH_START_UTC + 172800, 1u);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Before second gone\""));
    missing_sys_miss_twice(test);
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_STR(test, approval_kit_reply(), MISSING_SYS_ONLINE_APPROVE);
    missing_sys_watch(test, MISSING_SYS_REPEAT_S, 200u, MISSING_SYS_LIVE_BODY);
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 0u);
    missing_sys_watch(test, MISSING_SYS_REPEAT_S, 404u, "{}");
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 0u);
    missing_sys_watch(test, MISSING_SYS_FIRST_S, 404u, "{}");
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 0u);
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 503u, "{}");
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 1u);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"After second gone\""));
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_STR(test, approval_kit_reply(), MISSING_SYS_ONLINE_APPROVE);
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 0u);
}

static void missing_sys_find_note(const rows_data *data, const char *needle, char *out, size_t cap) {
    size_t nlen = strlen(needle);
    out[0] = '\0';
    for (uint32_t pos = 0u; pos + nlen <= data->bytes; pos++) {
        if (memcmp(data->tail + pos, needle, nlen) == 0) {
            size_t avail = (size_t)(data->bytes - pos);
            if (avail >= cap) avail = cap - 1u;
            memcpy(out, data->tail + pos, avail);
            out[avail] = '\0';
            return;
        }
    }
}

static bool missing_sys_open_page_reply(ctest_t *test, rows_data *data, rows_place *place) {
    call_request req;
    const posting_bench_record *record;
    call_reply reply;
    size_t args_len;
    missing_sys_hex(approval_kit_post()->post_id, missing_sys_post_hex);
    (void)snprintf(missing_sys_args, sizeof missing_sys_args, "{\"post_id\":\"%s\"}", missing_sys_post_hex);
    args_len = strlen(missing_sys_args);
    memset(&req, 0, sizeof req);
    req.ticket = (call_ticket){.conn = (3ull << ROWS_LOOK_BIT) | 9300u,
                               .person = APPROVAL_KIT_PERSON, .tool = POSTING_TOOL_SHOW, .caller = 1u};
    req.starts = 1u;
    req.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    req.args_bytes = (uint32_t)args_len;
    memcpy(missing_sys_req_buf, &req, sizeof req);
    memcpy(missing_sys_req_buf + sizeof req, missing_sys_args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7,
                                            missing_sys_req_buf, (uint32_t)(sizeof req + args_len)),
                 EVSTEP_DONE);
    record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_CALL_REPLY);
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (reply.is_error != 0u) return false;
    return rows_data_open(data, record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES,
                          &posting_columns_show_table) &&
           rows_data_next(data, place);
}

static void missing_sys_check_page_closed(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    CHECK(test, missing_sys_open_page_reply(test, &data, &place));
    cell = rows_data_text(&data, place, core_str_from_cstr("can_approve"), missing_sys_digits);
    CHECK(test, core_str_eq(cell, core_str_from_cstr("1")));
    missing_sys_find_note(&data, "look first: ", missing_sys_note_buf, sizeof missing_sys_note_buf);
    CHECK(test, strncmp(missing_sys_note_buf, MISSING_SYS_LOOK_CLOSED, strlen(MISSING_SYS_LOOK_CLOSED)) == 0);
}

static void missing_sys_close_by_service(ctest_t *test) {
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 404u, "{}");
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 404u, "{}");
    missing_sys_watch(test, MISSING_SYS_WATCH_S, 200u, "{\"localPosts\":[]}");
}

static void missing_sys_check_closed_views(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(MISSING_SYS_LOOK_CLOSED));
    CHECK(test, strstr(approval_kit_reply(), "\nonline: ") == NULL);
    CHECK(test, approval_kit_says("\nafter approve: it still has to be scheduled\n"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    missing_sys_hex(approval_kit_post()->post_id, missing_sys_post_hex);
    (void)snprintf(missing_sys_expect, sizeof missing_sys_expect,
                   "post %s rev=2 ch=3 state=draft ts=%lld action=approve reason=%s ",
                   missing_sys_post_hex, (long long)(approval_kit_post()->created_us / 1000000),
                   MISSING_SYS_LOOK_CLOSED);
    CHECK(test, approval_kit_says(missing_sys_expect));
    CHECK(test, !approval_kit_says("post_gone"));
    missing_sys_check_page_closed(test);
}

static void t_missing_sys_service_refused_closes_and_rejects_word(ctest_t *test) {
    uint32_t sends_before;
    uint32_t edits_before;
    missing_sys_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New text\""));
    missing_sys_close_by_service(test);
    CHECK(test, !missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_STR(test, approval_kit_reply(), MISSING_SYS_CLOSED);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("post_gone"));
    missing_sys_check_closed_views(test);
    sends_before = missing_sys_count_op(CHANNELS_OP_SEND);
    edits_before = missing_sys_count_op(CHANNELS_OP_EDIT);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, missing_sys_count_op(CHANNELS_OP_SEND), sends_before + 1u);
    CHECK_EQ_U64(test, missing_sys_count_op(CHANNELS_OP_EDIT), edits_before);
}

static void t_missing_sys_wrong_word_edit_gets_404_no_second_send(ctest_t *test) {
    e2e_answer_spec gone = {.status = 404u, .exchanged = 1u, .body = "{}"};
    uint32_t sends_before;
    missing_sys_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Wrong word edit\""));
    missing_sys_miss_twice(test);
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_approve(test));
    sends_before = missing_sys_send_or_edit_count();
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &gone), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
    CHECK_EQ_U64(test, missing_sys_send_or_edit_count(), sends_before + 1u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("pub_attention"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("online:"));
}

static void t_missing_sys_look_refuse_and_after_start(ctest_t *test) {
    uint32_t live_events;
    missing_sys_setup_live(test);
    missing_sys_miss_twice(test);
    live_events = approval_kit_count(EDITORIAL_PUB_LIVE);
    CHECK(test, missing_sys_resolve(test, ""));
    CHECK(test, approval_kit_says("If it is there, call resolve with outcome \"online\". "
                                  "If it is really gone, call withdraw, then edit, approve and schedule: "
                                  "it goes out as a new post."));
    CHECK(test, !missing_sys_resolve(test, ",\"outcome\":\"not_online\""));
    CHECK_EQ_STR(test, approval_kit_reply(),
                 "Nothing changed: Simple already takes this message for gone. "
                 "If it is really gone, call withdraw, then edit, approve and schedule: it goes out as a new post.\n");
    CHECK(test, !missing_sys_resolve(test, ",\"outcome\":\"send_again\""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), live_events);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 7300u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 7300u), EVSTEP_DONE);
    CHECK(test, missing_sys_resolve(test, ""));
    CHECK(test, approval_kit_says("If it is really gone, call withdraw."));
    CHECK(test, !approval_kit_says("then edit, approve and schedule"));
}

static void missing_sys_check_last_live(ctest_t *test, int64_t old_live) {
    const posting_bench_record *last_live = NULL;
    editorial_pub_live live_ev;
    for (uint32_t idx = 0u; idx < approval_kit_bench()->record_count; idx++) {
        if (approval_kit_bench()->records[idx].head.kind == EDITORIAL_PUB_LIVE) {
            last_live = &approval_kit_bench()->records[idx];
        }
    }
    CHECK(test, last_live != NULL);
    if (last_live == NULL) return;
    memcpy(&live_ev, last_live->payload, sizeof live_ev);
    CHECK_EQ_U64(test, live_ev.actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK_EQ_U64(test, live_ev.person, APPROVAL_KIT_PERSON);
    CHECK_EQ_I64(test, live_ev.live_utc, old_live);
    CHECK_EQ_U64(test, live_ev.remote_id_bytes, 0u);
    CHECK_EQ_U64(test, live_ev.url_bytes, 0u);
    CHECK_EQ_U64(test, missing_sys_pub()->person, APPROVAL_KIT_PERSON);
    CHECK_EQ_U64(test, missing_sys_pub()->actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK_EQ_U64(test, missing_sys_pub()->confirmed, 0u);
}

static void t_missing_sys_guards_rights_and_event_fields(ctest_t *test) {
    editorial_posting_editor_set viewer = {.person = MISSING_SYS_VIEWER, .role = 1u};
    int64_t old_live;
    uint32_t live_before;
    missing_sys_setup_live(test);
    old_live = missing_sys_pub()->live_utc;
    CHECK(test, !missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_says("Nothing changed: it is known that this post is online"));
    missing_sys_miss_twice(test);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_POSTING_EDITOR_SET, &viewer, sizeof viewer),
                 EVSTEP_DONE);
    (void)snprintf(missing_sys_args, sizeof missing_sys_args,
                   "{\"pub_id\":\"%s\",\"outcome\":\"online\"}", missing_sys_pub_hex);
    live_before = approval_kit_count(EDITORIAL_PUB_LIVE);
    missing_sys_call_as(test, POSTING_TOOL_RESOLVE, MISSING_SYS_VIEWER, missing_sys_args);
    CHECK(test, missing_sys_read_viewer_error());
    CHECK_EQ_STR(test, missing_sys_viewer_reply, "Refused: only a person with the approver right may approve posts.\n");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), live_before);
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), live_before + 1u);
    missing_sys_check_last_live(test, old_live);
}

static void missing_sys_check_old_log_typed(ctest_t *test) {
    editorial_pub_live typed;
    channels_gone gone;
    ev_head head;
    pub_marks_init(&missing_sys_marks);
    memset(&gone, 0, sizeof gone);
    memcpy(gone.pub_id, missing_sys_pub_id, EDITORIAL_ID_BYTES);
    gone.gone_utc = MISSING_SYS_SOON + 100;
    gone.channel = MISSING_SYS_GOOGLE;
    gone.absent_count = 2u;
    head = (ev_head){.kind = CHANNELS_GONE, .len = sizeof gone};
    CHECK(test, pub_marks_fold(&missing_sys_marks, &head, &gone));
    memset(&typed, 0, sizeof typed);
    memcpy(typed.pub_id, missing_sys_pub_id, EDITORIAL_ID_BYTES);
    typed.channel = MISSING_SYS_GOOGLE;
    typed.actor = EDITORIAL_PUB_ACTOR_PERSON;
    typed.person = APPROVAL_KIT_PERSON;
    typed.remote_id_bytes = 6u;
    memset(missing_sys_live_buf, 0, sizeof missing_sys_live_buf);
    memcpy(missing_sys_live_buf, &typed, sizeof typed);
    memcpy(missing_sys_live_buf + sizeof typed, "live41", 6u);
    head = (ev_head){.kind = EDITORIAL_PUB_LIVE, .len = EDITORIAL_PUB_LIVE_BYTES + 6u};
    CHECK(test, pub_marks_fold(&missing_sys_marks, &head, missing_sys_live_buf));
    CHECK(test, pub_marks_find(&missing_sys_marks, missing_sys_pub_id, MISSING_SYS_GOOGLE) == NULL);
}

static void t_missing_sys_replay_and_old_log_typed_number(ctest_t *test) {
    missing_sys_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Text after miss\""));
    missing_sys_miss_twice(test);
    CHECK(test, missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    (void)snprintf(missing_sys_show_before, sizeof missing_sys_show_before, "%s", approval_kit_reply());
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    (void)snprintf(missing_sys_wait_before, sizeof missing_sys_wait_before, "%s", approval_kit_reply());
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    (void)snprintf(missing_sys_alerts_before, sizeof missing_sys_alerts_before, "%s", approval_kit_reply());
    memcpy(&missing_sys_marks_before, posting_bench_marks(approval_kit_bench()), sizeof missing_sys_marks_before);
    memcpy(&missing_sys_watch_before, posting_bench_watch(approval_kit_bench()), sizeof missing_sys_watch_before);
    approval_kit_restart(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK_EQ_STR(test, approval_kit_reply(), missing_sys_show_before);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK_EQ_STR(test, approval_kit_reply(), missing_sys_wait_before);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_STR(test, approval_kit_reply(), missing_sys_alerts_before);
    CHECK_EQ_MEM(test, posting_bench_marks(approval_kit_bench()), sizeof missing_sys_marks_before,
                 &missing_sys_marks_before, sizeof missing_sys_marks_before);
    CHECK_EQ_MEM(test, posting_bench_watch(approval_kit_bench()), sizeof missing_sys_watch_before,
                 &missing_sys_watch_before, sizeof missing_sys_watch_before);
    CHECK_EQ_U64(test, missing_sys_alert_count(POSTING_ALERT_POST_GONE), 0u);
    CHECK(test,
          pub_marks_find(posting_bench_marks(approval_kit_bench()), missing_sys_pub_id, MISSING_SYS_GOOGLE) == NULL);
    missing_sys_check_old_log_typed(test);
}

static void t_missing_sys_withdrawn_stays_refused(ctest_t *test) {
    missing_sys_setup_live(test);
    missing_sys_miss_twice(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ",\"reason_code\":1"));
    CHECK(test, !missing_sys_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_says("Nothing changed: it is known how this publication ended"));
}

CTEST_SUITE("posting_missing_system",
            {"resolve_online_approve_and_send", t_missing_sys_resolve_online_approve_and_send},
            {"number_check_and_stale_wording", t_missing_sys_number_check_and_stale_wording},
            {"watch_restarts_and_second_word", t_missing_sys_watch_restarts_and_second_word},
            {"service_refused_closes_and_rejects_word", t_missing_sys_service_refused_closes_and_rejects_word},
            {"wrong_word_edit_gets_404_no_second_send", t_missing_sys_wrong_word_edit_gets_404_no_second_send},
            {"look_refuse_and_after_start", t_missing_sys_look_refuse_and_after_start},
            {"guards_rights_and_event_fields", t_missing_sys_guards_rights_and_event_fields},
            {"replay_and_old_log_typed_number", t_missing_sys_replay_and_old_log_typed_number},
            {"withdrawn_stays_refused", t_missing_sys_withdrawn_stays_refused})
