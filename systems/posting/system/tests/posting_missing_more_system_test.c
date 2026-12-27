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
    MISSING_MORE_GOOGLE = 3,
    MISSING_MORE_CAN_BOTH = 3,
    MISSING_MORE_SOON = POSTING_BENCH_START_UTC + 50,
    MISSING_MORE_WATCH_S = 900,
    MISSING_MORE_REPEAT_S = 21600,
    MISSING_MORE_FIRST_S = 601,
    MISSING_MORE_WAIT_TICKS = 40,
    MISSING_MORE_SHORT_S = 5
};

static const char MISSING_MORE_LIVE_BODY[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}";
static const char MISSING_MORE_REFUSED_BODY[] =
    "{\"error\":{\"code\":400,\"status\":\"INVALID_ARGUMENT\",\"message\":\"no\"}}";
static const char MISSING_MORE_STILL_LIVE[] =
    "Nothing changed: it is known that this post is online, or somebody settled it already. "
    "If its message is gone from the channel, call withdraw, then do what its answer says. "
    "How to check: open channel 3 and look for a post that begins \"";

static uint8_t missing_more_pub_id[EDITORIAL_ID_BYTES];
static char missing_more_pub_hex[33];
static char missing_more_args[256];
static unsigned char missing_more_req_buf[512];
static char missing_more_digits[ROWS_DIGITS_BYTES];
static char missing_more_note_buf[512];
static char missing_more_withdraw_a[1024];
static char missing_more_withdraw_b[1024];
static outcall_want missing_more_want_a;
static outcall_want missing_more_want_b;
static unsigned char missing_more_tail_a[256];
static unsigned char missing_more_tail_b[256];
static uint32_t missing_more_tail_len_a;
static uint32_t missing_more_tail_len_b;
static char missing_more_old_hash[65];
static char missing_more_online_before[512];
static char missing_more_online_after[512];
static char missing_more_where_before[1024];
static char missing_more_where_after[1024];
static char missing_more_expected[512];

static void missing_more_hex(const uint8_t bytes[EDITORIAL_ID_BYTES], char out[33]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t idx = 0u; idx < EDITORIAL_ID_BYTES; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
    out[32] = '\0';
}

static bool missing_more_resolve(ctest_t *test, const char *more) {
    (void)snprintf(missing_more_args, sizeof missing_more_args,
                   "{\"pub_id\":\"%s\"%s}", missing_more_pub_hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, missing_more_args);
}

static void missing_more_watch(ctest_t *test, uint32_t step_s, uint16_t status, const char *body) {
    e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    uint32_t looks = approval_kit_count(CHANNELS_WATCH_STARTED);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), step_s), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), looks + 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void missing_more_setup_live(ctest_t *test) {
    approval_kit_open(test, MISSING_MORE_GOOGLE, MISSING_MORE_CAN_BOTH);
    approval_kit_schedule(test, MISSING_MORE_GOOGLE, MISSING_MORE_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, MISSING_MORE_LIVE_BODY);
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, MISSING_MORE_GOOGLE, missing_more_pub_id));
    missing_more_hex(missing_more_pub_id, missing_more_pub_hex);
}

static void missing_more_miss_twice(ctest_t *test) {
    missing_more_watch(test, MISSING_MORE_WATCH_S, 404u, "{}");
    missing_more_watch(test, MISSING_MORE_WATCH_S, 404u, "{}");
    missing_more_watch(test, MISSING_MORE_WATCH_S, 503u, "{}");
}

static uint32_t missing_more_alert_count(uint8_t kind) {
    const posting_alerts_state *alerts = posting_bench_alerts(approval_kit_bench());
    uint32_t total = 0u;
    if (alerts == NULL) return 0u;
    for (uint32_t slot = 0u; slot < POSTING_ALERTS_CAP; slot++) {
        if (alerts->records[slot].active != 0u && alerts->records[slot].kind == kind) total += 1u;
    }
    return total;
}

static void missing_more_save_tail(const rawfile_record *rec, unsigned char *tail_out, uint32_t *tail_len_out) {
    uint32_t tail_len;
    if (tail_out == NULL || tail_len_out == NULL || rec->head.len < sizeof(outcall_want)) return;
    tail_len = rec->head.len - (uint32_t)sizeof(outcall_want);
    if (tail_len > 256u) return;
    *tail_len_out = tail_len;
    memcpy(tail_out, rec->payload + sizeof(outcall_want), tail_len);
}

static bool missing_more_take_want(const rawfile_record *rec, uint16_t operation, outcall_want *last_out) {
    outcall_want want;
    if (rec->head.kind != CHANNELS_OUTCALL_WANT || rec->head.len < sizeof want) return false;
    memcpy(&want, rec->payload, sizeof want);
    if (want.operation != operation) return false;
    if (last_out != NULL) *last_out = want;
    return true;
}

static uint32_t missing_more_count_wants(uint16_t operation, outcall_want *last_out,
                                         unsigned char *tail_out, uint32_t *tail_len_out) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0u;
    uint32_t total = 0u;
    rawfile_record rec;
    if (last_out != NULL) memset(last_out, 0, sizeof *last_out);
    if (tail_len_out != NULL) *tail_len_out = 0u;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (missing_more_take_want(&rec, operation, last_out)) {
            total += 1u;
            missing_more_save_tail(&rec, tail_out, tail_len_out);
        }
        offset += rec.size;
    }
    return total;
}

static const publications_record *missing_more_pub(void) {
    return publications_by_id(posting_bench_pubs(approval_kit_bench()), missing_more_pub_id);
}

static void missing_more_copy_line(const char *text, const char *prefix, char *out, size_t cap) {
    const char *start = strstr(text, prefix);
    const char *end;
    size_t len;
    out[0] = '\0';
    if (start == NULL || cap == 0u) return;
    end = strchr(start, '\n');
    len = end == NULL ? strlen(start) : (size_t)(end - start);
    if (len >= cap) len = cap - 1u;
    memcpy(out, start, len);
    out[len] = '\0';
}

static void t_missing_more_withdraw_matches_unworded(ctest_t *test) {
    uint32_t deletes_a;
    uint32_t deletes_b;
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ",\"reason_code\":1"));
    (void)snprintf(missing_more_withdraw_a, sizeof missing_more_withdraw_a, "%s", approval_kit_reply());
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), 1u), EVSTEP_DONE);
    deletes_a = missing_more_count_wants(CHANNELS_OP_DELETE, &missing_more_want_a,
                                         missing_more_tail_a, &missing_more_tail_len_a);
    CHECK_EQ_U64(test, deletes_a, 1u);

    missing_more_setup_live(test);
    missing_more_miss_twice(test);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ",\"reason_code\":1"));
    (void)snprintf(missing_more_withdraw_b, sizeof missing_more_withdraw_b, "%s", approval_kit_reply());
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), 1u), EVSTEP_DONE);
    deletes_b = missing_more_count_wants(CHANNELS_OP_DELETE, &missing_more_want_b,
                                         missing_more_tail_b, &missing_more_tail_len_b);
    CHECK_EQ_U64(test, deletes_b, 1u);
    CHECK_EQ_STR(test, missing_more_withdraw_b, missing_more_withdraw_a);
    CHECK_EQ_U64(test, missing_more_want_b.operation, missing_more_want_a.operation);
    CHECK_EQ_U64(test, missing_more_want_b.service, missing_more_want_a.service);
    CHECK_EQ_U64(test, missing_more_want_b.budget_ms, missing_more_want_a.budget_ms);
    CHECK_EQ_U64(test, missing_more_want_b.attempts_max, missing_more_want_a.attempts_max);
    CHECK_EQ_MEM(test, missing_more_want_b.arg, sizeof missing_more_want_b.arg,
                 missing_more_want_a.arg, sizeof missing_more_want_a.arg);
    CHECK_EQ_MEM(test, missing_more_tail_b, missing_more_tail_len_b,
                 missing_more_tail_a, missing_more_tail_len_a);
}

static uint32_t missing_more_cut_note(char *line) {
    char *note = strstr(line, " note=");
    char *next = note == NULL ? NULL : strstr(note, " address=");
    if (note == NULL) return 0u;
    if (next == NULL) *note = '\0';
    else memmove(note, next, strlen(next) + 1u);
    return 1u;
}

static void missing_more_check_same_lines(ctest_t *test) {
    CHECK(test, missing_more_online_before[0] != '\0');
    CHECK_EQ_STR(test, missing_more_online_after, missing_more_online_before);
    CHECK_EQ_U64(test, missing_more_cut_note(missing_more_where_after), 1u);
    CHECK_EQ_U64(test, missing_more_cut_note(missing_more_where_before), 1u);
    CHECK_EQ_STR(test, missing_more_where_after, missing_more_where_before);
}

static void t_missing_more_show_where_online_and_not_typed(ctest_t *test) {
    core_str_t typed;
    char event_args[64];
    char event_hex[33];
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Waiting new text\""));
    missing_more_hex(approval_kit_post()->event_id, event_hex);
    (void)snprintf(event_args, sizeof event_args, "{\"event_id\":\"%s\"}", event_hex);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    missing_more_copy_line(approval_kit_reply(), "online:", missing_more_online_before,
                           sizeof missing_more_online_before);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE, event_args));
    missing_more_copy_line(approval_kit_reply(), "ch=", missing_more_where_before,
                           sizeof missing_more_where_before);
    missing_more_miss_twice(test);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    missing_more_copy_line(approval_kit_reply(), "online:", missing_more_online_after,
                           sizeof missing_more_online_after);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE, event_args));
    missing_more_copy_line(approval_kit_reply(), "ch=", missing_more_where_after,
                           sizeof missing_more_where_after);
    missing_more_check_same_lines(test);
    typed = pub_follow_typed_number_of(posting_bench_pubs(approval_kit_bench()), missing_more_pub());
    CHECK_EQ_U64(test, typed.len, 0u);
    CHECK_EQ_U64(test, missing_more_pub()->remote_id_bytes, 6u);
}

static void missing_more_make_manual_live(ctest_t *test) {
    e2e_answer_spec busy = {.status = 503u, .exchanged = 1u, .body = "{}"};
    approval_kit_open(test, MISSING_MORE_GOOGLE, MISSING_MORE_CAN_BOTH);
    approval_kit_schedule(test, MISSING_MORE_GOOGLE, MISSING_MORE_SOON);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    for (uint32_t turn = 0u; turn < MISSING_MORE_WAIT_TICKS; turn++) {
        uint32_t calls = approval_kit_calls();
        if (approval_kit_count(EDITORIAL_PUB_WAITS_PERSON) > 0u) break;
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(),
                                             turn < 8u ? MISSING_MORE_SHORT_S : MISSING_MORE_WATCH_S),
                     EVSTEP_DONE);
        if (approval_kit_calls() != calls) {
            CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
        }
    }
    CHECK(test, approval_kit_count(EDITORIAL_PUB_WAITS_PERSON) > 0u);
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, MISSING_MORE_GOOGLE, missing_more_pub_id));
    missing_more_hex(missing_more_pub_id, missing_more_pub_hex);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\",\"message\":\"live41\""));
}

static void t_missing_more_manual_typed_number_then_missed(ctest_t *test) {
    static const char *const OUTCOMES[4] = {
        "",
        ",\"outcome\":\"online\"",
        ",\"outcome\":\"send_again\"",
        ",\"outcome\":\"not_online\""
    };
    missing_more_make_manual_live(test);
    missing_more_miss_twice(test);
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_POST_GONE), 1u);
    CHECK(test, pub_follow_typed_number_of(posting_bench_pubs(approval_kit_bench()), missing_more_pub()).len == 6u);
    (void)snprintf(missing_more_expected, sizeof missing_more_expected,
                   "%s", MISSING_MORE_STILL_LIVE);
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        CHECK(test, !missing_more_resolve(test, OUTCOMES[idx]));
        CHECK(test, strncmp(approval_kit_reply(), missing_more_expected, strlen(missing_more_expected)) == 0);
        CHECK(test, approval_kit_says("Nothing changed: it is known that this post is online, or somebody settled it "
                                      "already. If its message is gone from the channel, call withdraw, then do what "
                                      "its answer says."));
    }
}

static void t_missing_more_other_alert_stays_open(ctest_t *test) {
    e2e_answer_spec refused = {.status = 400u, .exchanged = 1u, .body = MISSING_MORE_REFUSED_BODY};
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Refused change\""));
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &refused), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_PUB_ATTENTION), 1u);
    missing_more_miss_twice(test);
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_POST_GONE), 1u);
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_PUB_ATTENTION), 1u);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_POST_GONE), 0u);
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_PUB_ATTENTION), 1u);
}

static void missing_more_read_notes(const rows_data *data, char *note_out, size_t note_cap) {
    static const char needle[] = "if it is there, call resolve with pub_id=";
    size_t nlen = strlen(needle);
    note_out[0] = '\0';
    for (uint32_t pos = 0u; pos + nlen <= data->bytes; pos++) {
        if (memcmp(data->tail + pos, needle, nlen) == 0) {
            size_t avail = (size_t)(data->bytes - pos);
            if (avail >= note_cap) avail = note_cap - 1u;
            memcpy(note_out, data->tail + pos, avail);
            note_out[avail] = '\0';
            return;
        }
    }
}

static bool missing_more_send_page_req(const char *args) {
    size_t args_len = strlen(args);
    call_request req;
    memset(&req, 0, sizeof req);
    req.ticket = (call_ticket){.conn = (3ull << ROWS_LOOK_BIT) | 9200u,
                               .person = APPROVAL_KIT_PERSON, .tool = POSTING_TOOL_SHOW, .caller = 1u};
    req.starts = 1u;
    req.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    req.args_bytes = (uint32_t)args_len;
    memcpy(missing_more_req_buf, &req, sizeof req);
    memcpy(missing_more_req_buf + sizeof req, args, args_len);
    return posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7,
                                missing_more_req_buf, (uint32_t)(sizeof req + args_len)) == EVSTEP_DONE;
}

static bool missing_more_show_page(ctest_t *test, char can_out[8], char *note_out, size_t note_cap) {
    char args[96];
    const posting_bench_record *record;
    call_reply reply;
    rows_data data;
    rows_place place = {0};
    core_str_t cell;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\"}", APPROVAL_KIT_EVENT);
    CHECK(test, missing_more_send_page_req(args));
    record = posting_bench_first_kind(approval_kit_bench(), EDITORIAL_CALL_REPLY);
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (!rows_data_open(&data, record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES,
                        &posting_columns_show_table)) {
        return false;
    }
    if (!rows_data_next(&data, &place)) return false;
    cell = rows_data_text(&data, place, core_str_from_cstr("can_approve"), missing_more_digits);
    if (cell.len >= 8u) return false;
    memcpy(can_out, cell.ptr, cell.len);
    can_out[cell.len] = '\0';
    missing_more_read_notes(&data, note_out, note_cap);
    return reply.is_error == 0u;
}

static void t_missing_more_page_can_approve_and_note(ctest_t *test) {
    char can_approve[8];
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Page test\""));
    missing_more_miss_twice(test);
    CHECK(test, missing_more_show_page(test, can_approve, missing_more_note_buf, sizeof missing_more_note_buf));
    CHECK_EQ_STR(test, can_approve, "0");
    CHECK(test, strstr(missing_more_note_buf, "call resolve with pub_id=") != NULL);
    CHECK(test, strstr(missing_more_note_buf, "and outcome online") != NULL);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, missing_more_show_page(test, can_approve, missing_more_note_buf, sizeof missing_more_note_buf));
    CHECK_EQ_STR(test, can_approve, "1");
}

static void missing_more_check_still_gone(ctest_t *test) {
    bool found = false;
    for (uint32_t slot = 0u; slot < CHAN_WATCH_CAP; slot++) {
        const chan_watch_item *item = &posting_bench_watch(approval_kit_bench())->items[slot];
        if (memcmp(item->pub_id, missing_more_pub_id, EDITORIAL_ID_BYTES) == 0) {
            CHECK_EQ_U64(test, item->state, CHAN_WATCH_STATE_GONE);
            found = true;
        }
    }
    CHECK(test, found);
}

static void t_missing_more_watch_expired_closes_without_look(ctest_t *test) {
    channels_watch_until_set until;
    ports_wall_time_t wall = {0};
    uint32_t looks_after;
    uint32_t sends_after;
    missing_more_setup_live(test);
    missing_more_miss_twice(test);
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_POST_GONE), 1u);
    CHECK_EQ_I64(test, simclock_wall_now(&approval_kit_bench()->clock, &wall), PORTS_WALL_OK);
    memset(&until, 0, sizeof until);
    memcpy(until.pub_id, missing_more_pub_id, EDITORIAL_ID_BYTES);
    until.channel = MISSING_MORE_GOOGLE;
    until.until_utc = wall.sec;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_WATCH_UNTIL_SET, &until, sizeof until),
                 EVSTEP_DONE);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\""));
    CHECK_EQ_U64(test, missing_more_alert_count(POSTING_ALERT_POST_GONE), 0u);
    missing_more_check_still_gone(test);
    looks_after = approval_kit_count(CHANNELS_WATCH_STARTED);
    sends_after = missing_more_count_wants(CHANNELS_OP_SEND, NULL, NULL, NULL) +
                  missing_more_count_wants(CHANNELS_OP_EDIT, NULL, NULL, NULL);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), MISSING_MORE_REPEAT_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), MISSING_MORE_FIRST_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), MISSING_MORE_WATCH_S), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_WATCH_STARTED), looks_after);
    CHECK_EQ_U64(test, missing_more_count_wants(CHANNELS_OP_SEND, NULL, NULL, NULL) +
                           missing_more_count_wants(CHANNELS_OP_EDIT, NULL, NULL, NULL),
                 sends_after);
}

static void missing_more_save_hash(ctest_t *test, char out[65]) {
    const char *label = "content_hash: ";
    const char *found;
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    memcpy(out, found + strlen(label), 64u);
    out[64] = '\0';
}

static bool missing_more_approve_with_hash(ctest_t *test, const char *hash) {
    char more[96];
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", hash);
    return approval_kit_post_tool(test, POSTING_TOOL_APPROVE, more);
}

static void t_missing_more_old_hash_still_accepted(ctest_t *test) {
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Old hash test\""));
    missing_more_save_hash(test, missing_more_old_hash);
    missing_more_miss_twice(test);
    CHECK(test, missing_more_resolve(test, ",\"outcome\":\"online\""));
    CHECK(test, missing_more_approve_with_hash(test, missing_more_old_hash));
}

static void t_missing_more_old_hash_refused_after_close(ctest_t *test) {
    uint32_t sends;
    uint32_t edits;
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Before service close\""));
    missing_more_save_hash(test, missing_more_old_hash);
    missing_more_watch(test, MISSING_MORE_WATCH_S, 404u, "{}");
    missing_more_watch(test, MISSING_MORE_WATCH_S, 404u, "{}");
    missing_more_watch(test, MISSING_MORE_WATCH_S, 200u, "{\"localPosts\":[]}");
    sends = missing_more_count_wants(CHANNELS_OP_SEND, NULL, NULL, NULL);
    edits = missing_more_count_wants(CHANNELS_OP_EDIT, NULL, NULL, NULL);
    CHECK(test, !missing_more_approve_with_hash(test, missing_more_old_hash));
    CHECK(test, approval_kit_says("show"));
    CHECK_EQ_U64(test, missing_more_count_wants(CHANNELS_OP_SEND, NULL, NULL, NULL), sends);
    CHECK_EQ_U64(test, missing_more_count_wants(CHANNELS_OP_EDIT, NULL, NULL, NULL), edits);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, missing_more_count_wants(CHANNELS_OP_SEND, NULL, NULL, NULL), sends + 1u);
    CHECK_EQ_U64(test, missing_more_count_wants(CHANNELS_OP_EDIT, NULL, NULL, NULL), edits);
}

static void t_missing_more_old_hash_refused_after_withdraw(ctest_t *test) {
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Before withdraw\""));
    missing_more_save_hash(test, missing_more_old_hash);
    missing_more_miss_twice(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ",\"reason_code\":1"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"After withdraw\""));
    CHECK(test, !missing_more_approve_with_hash(test, missing_more_old_hash));
    CHECK(test, approval_kit_says("show"));
}

static void t_missing_more_service_closed_after_start(ctest_t *test) {
    missing_more_setup_live(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"New text after start\""));
    missing_more_watch(test, MISSING_MORE_WATCH_S, 404u, "{}");
    missing_more_watch(test, MISSING_MORE_WATCH_S, 404u, "{}");
    missing_more_watch(test, MISSING_MORE_WATCH_S, 200u, "{\"localPosts\":[]}");
    missing_more_save_hash(test, missing_more_old_hash);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 5000u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    missing_more_copy_line(approval_kit_reply(), "do:", missing_more_online_after, sizeof missing_more_online_after);
    CHECK_EQ_STR(test, missing_more_online_after, "do: the event has begun, nothing to do");
    CHECK(test, !approval_kit_says("goes out as a new post"));
    CHECK(test, !approval_kit_says("content_hash: "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK_EQ_STR(test, approval_kit_reply(), "waiting: 0\n");
    CHECK(test, !missing_more_approve_with_hash(test, missing_more_old_hash));
    CHECK(test, approval_kit_says("Not approved: the event has begun, and a new post goes out only before the start"));
}

CTEST_SUITE("posting_missing_more_system",
            {"withdraw_matches_unworded", t_missing_more_withdraw_matches_unworded},
            {"show_where_online_and_not_typed", t_missing_more_show_where_online_and_not_typed},
            {"manual_typed_number_then_missed", t_missing_more_manual_typed_number_then_missed},
            {"other_alert_stays_open", t_missing_more_other_alert_stays_open},
            {"page_can_approve_and_note", t_missing_more_page_can_approve_and_note},
            {"watch_expired_closes_without_look", t_missing_more_watch_expired_closes_without_look},
            {"old_hash_still_accepted", t_missing_more_old_hash_still_accepted},
            {"old_hash_refused_after_close", t_missing_more_old_hash_refused_after_close},
            {"old_hash_refused_after_withdraw", t_missing_more_old_hash_refused_after_withdraw},
            {"service_closed_after_start", t_missing_more_service_closed_after_start})
