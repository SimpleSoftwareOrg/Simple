#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { SCHED_SYS_PERSON = 20, SCHED_SYS_EVENT_S = 216000, SCHED_SYS_RHYTHM_S = 115200 };

static posting_bench sched_sys_bench;
static unsigned char sched_sys_payload[CALL_REQUEST_BYTES + 512];
static char sched_sys_args[256];
static char sched_sys_reply[4096];
static uint8_t sched_sys_post[EDITORIAL_ID_BYTES];
static char sched_sys_hex[33];

static bool sched_sys_read_reply(void) {
    const posting_bench_record *record = posting_bench_first_kind(&sched_sys_bench, EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t text;
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    if (!core_buf_init(&text, sched_sys_reply, sizeof sched_sys_reply - 1u)) return false;
    if (rows_render(record->payload + sizeof reply, record->head.len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) {
        return false;
    }
    sched_sys_reply[text.len] = '\0';
    return reply.is_error == 0;
}

static bool sched_sys_tool(ctest_t *test, uint16_t tool, const char *more) {
    call_request request = {.ticket = {.conn = 9000u, .person = SCHED_SYS_PERSON, .tool = tool, .caller = 1u},
                            .starts = 1u, .address = {.system = 1u, .slot = EDITORIAL_SCOPE}};
    int args_len = snprintf(sched_sys_args, sizeof sched_sys_args, "{\"post_id\":\"%s\"%s}", sched_sys_hex, more);
    memset(sched_sys_reply, 0, sizeof sched_sys_reply);
    request.args_bytes = (uint32_t)args_len;
    memcpy(sched_sys_payload, &request, sizeof request);
    memcpy(sched_sys_payload + sizeof request, sched_sys_args, (size_t)args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&sched_sys_bench, POSTING_FOREIGN_CALL_REQUEST_7, sched_sys_payload,
                                            (uint32_t)sizeof request + (uint32_t)args_len), EVSTEP_DONE);
    return sched_sys_read_reply();
}

static evstep_rc sched_sys_put_event(int64_t start_s, uint8_t status) {
    calendar_event_set event = {.start_utc = POSTING_BENCH_START_UTC + start_s,
                                .end_utc = POSTING_BENCH_START_UTC + start_s + 10800, .brand = 1u, .status = status};
    posting_bench_id(event.event_id, 0xE1u, 1u);
    return posting_bench_routed(&sched_sys_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static evstep_rc sched_sys_name_event(void) {
    static const char name[] = "Winter Show";
    unsigned char payload[sizeof(calendar_put_name) + sizeof name - 1u];
    calendar_put_name event = {.text_bytes = sizeof name - 1u};
    posting_bench_id(event.event_id, 0xE1u, 1u);
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, name, sizeof name - 1u);
    return posting_bench_routed(&sched_sys_bench, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, payload, sizeof payload);
}

static evstep_rc sched_sys_enable_channel(void) {
    unsigned char payload[sizeof(editorial_channel_set) + 5u];
    editorial_channel_set req = {.channel = 1u, .mode = 1u, .enabled = 1u, .lang_count = 1u, .name_bytes = 5u};
    editorial_route_set route = {.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u, .enabled = 1u,
                                 .lang = {'e', 'n'}};
    memcpy(payload, &req, sizeof req);
    memcpy(payload + sizeof req, "board", 5u);
    if (posting_bench_step(&sched_sys_bench, EDITORIAL_CHANNEL_SET, payload, sizeof payload) != EVSTEP_DONE) {
        return EVSTEP_ARG;
    }
    return posting_bench_step(&sched_sys_bench, EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static void sched_sys_rules(ctest_t *test, uint8_t hour) {
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800, .dst_start_month = 3,
                                    .dst_start_hour_utc = 1, .dst_end_month = 10, .dst_end_hour_utc = 1};
    editorial_rule_cadence_set rhythm = {.lead_s = 86400, .max_per_day = 1, .channel = 1, .pref_hour = hour};
    CHECK_EQ_I64(test, posting_bench_step(&sched_sys_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&sched_sys_bench, EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm),
                 EVSTEP_DONE);
}

static void sched_sys_people(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = SCHED_SYS_PERSON, .role = 2u};
    editorial_posting_approver_set approver = {.person = SCHED_SYS_PERSON, .enabled = 1u};
    ev_started started = {.starts = 1u};
    posting_bench *bench = &sched_sys_bench;
    CHECK_EQ_I64(test, posting_bench_step(bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(bench, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE);
}

static void sched_sys_give_key(ctest_t *test) {
    channels_key_changed event = {0};
    event.at_utc = POSTING_BENCH_START_UTC;
    event.change = 1u;
    event.key = POSTING_KEYS_TELEGRAM_BOT_LIVE;
    event.action = CHANNELS_KEY_SET;
    event.person = SCHED_SYS_PERSON;
    event.is_set = 1u;
    event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(&sched_sys_bench, CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static void sched_sys_setup_with(ctest_t *test, int64_t start_s, uint8_t hour, uint8_t flags) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    e2e_chan_spec channel = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u};
    CHECK(test, e2e_open(&sched_sys_bench));
    sched_sys_people(test);
    CHECK_EQ_I64(test, e2e_set_channel(&sched_sys_bench, &channel), EVSTEP_DONE);
    CHECK_EQ_I64(test, sched_sys_enable_channel(), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&sched_sys_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    if ((flags & 1u) != 0u) CHECK_EQ_I64(test, e2e_set_switch(&sched_sys_bench, 1u, 1u), EVSTEP_DONE);
    if ((flags & 2u) != 0u) sched_sys_give_key(test);
    sched_sys_rules(test, hour);
    CHECK_EQ_I64(test, sched_sys_put_event(start_s, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, sched_sys_name_event(), EVSTEP_DONE);
    posting_bench_id(event_id, 0xE1u, 1u);
    CHECK(test, drafting_post_id(event_id, 1u, "en", sched_sys_post));
    for (size_t index = 0; index < sizeof sched_sys_post; index++) {
        (void)snprintf(sched_sys_hex + index * 2u, 3u, "%02x", sched_sys_post[index]);
    }
}

static void sched_sys_setup(ctest_t *test, int64_t start_s, uint8_t hour) {
    sched_sys_setup_with(test, start_s, hour, 3u);
}

static void sched_sys_approve(ctest_t *test) {
    char more[96];
    const char *shown = NULL;
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SHOW, ""));
    shown = strstr(sched_sys_reply, "content_hash: ");
    CHECK(test, shown != NULL);
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", shown == NULL ? "" : shown + 14);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_APPROVE, more));
}

static uint8_t sched_sys_state(void) {
    const posts_entry *entry = posts_find(posting_bench_posts(&sched_sys_bench), sched_sys_post);
    return entry == NULL ? 0u : entry->state;
}

static uint32_t sched_sys_due_after(ctest_t *test, uint32_t advance_s) {
    CHECK_EQ_I64(test, posting_bench_tick(&sched_sys_bench, advance_s), EVSTEP_DONE);
    return posting_bench_count_kind(&sched_sys_bench, EDITORIAL_PUB_DUE);
}

static void sched_sys_plan_by_rhythm(ctest_t *test) {
    sched_sys_setup(test, SCHED_SYS_EVENT_S, 18u);
    sched_sys_approve(test);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_APPROVED_STATE);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ""));
    CHECK(test, strstr(sched_sys_reply, "goes out on board: Saturday, 16 January 2027 at 18:00 venue time") != NULL);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_sched_sys_rhythm_time_is_sent_once(ctest_t *test) {
    sched_sys_plan_by_rhythm(test);
    CHECK_EQ_U64(test, sched_sys_due_after(test, SCHED_SYS_RHYTHM_S - 1u), 0);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 1u), 1);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(sched_sys_reply, "already handed over for sending") != NULL);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
}

static void t_sched_sys_cancelled_event_sends_nothing(ctest_t *test) {
    sched_sys_plan_by_rhythm(test);
    CHECK_EQ_I64(test, sched_sys_put_event(SCHED_SYS_EVENT_S, 3u), EVSTEP_DONE);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK_EQ_U64(test, sched_sys_due_after(test, SCHED_SYS_RHYTHM_S), 0);
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(sched_sys_reply, "the event was cancelled") != NULL);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
}

static void t_sched_sys_moved_event_sends_nothing(ctest_t *test) {
    sched_sys_plan_by_rhythm(test);
    CHECK_EQ_I64(test, sched_sys_put_event(SCHED_SYS_RHYTHM_S - 3600, 1u), EVSTEP_DONE);
    CHECK(test, sched_sys_state() != EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_U64(test, sched_sys_due_after(test, SCHED_SYS_RHYTHM_S), 0);
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
}

static void t_sched_sys_late_approval_waits(ctest_t *test) {
    sched_sys_setup(test, 39600, 9u);
    sched_sys_approve(test);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ""));
    CHECK(test, strstr(sched_sys_reply, "gives no free time before the start") != NULL);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 3600u), 0);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(sched_sys_reply, "goes out now on board: Friday, 15 January 2027 at 11:01 venue time") != NULL);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 1u), 1);
}

static void t_sched_sys_missed_post_goes_out_after_a_new_approval(ctest_t *test) {
    sched_sys_plan_by_rhythm(test);
    CHECK_EQ_I64(test, e2e_set_switch(&sched_sys_bench, 1u, 0u), EVSTEP_DONE);
    CHECK_EQ_U64(test, sched_sys_due_after(test, SCHED_SYS_RHYTHM_S + 21601u), 0);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, strstr(sched_sys_reply, "state: missed, planned for 2027-01-16 18:00, not sent: the channel was switched off; it was"
                                         " more than 6 h late\n") != NULL);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Same words again\""));
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(sched_sys_reply, "this post is not approved yet") != NULL);
    sched_sys_approve(test);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK_EQ_U64(test, sched_sys_due_after(test, 1u), 1);
}

static void t_sched_sys_channel_off_and_key_unknown(ctest_t *test) {
    sched_sys_setup_with(test, SCHED_SYS_EVENT_S, 18u, 2u);
    sched_sys_approve(test);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ""));
    CHECK(test, strstr(sched_sys_reply,
                       "is planned for board: Saturday, 16 January 2027 at 18:00 venue time"
                       " (due_utc 1800115200), but as things stand it will not go out:"
                       " nothing goes out while publishing is switched off;"
                       " when it is switched on in time, it goes out by itself at that time.") != NULL);
    CHECK(test, strstr(sched_sys_reply, "goes out on board") == NULL);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_SCHEDULED_STATE);
    sched_sys_setup_with(test, SCHED_SYS_EVENT_S, 18u, 1u);
    sched_sys_approve(test);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ""));
    CHECK(test, strstr(sched_sys_reply,
                       "is planned for board: Saturday, 16 January 2027 at 18:00 venue time"
                       " (due_utc 1800115200); it is not known whether the key is there.") != NULL);
    CHECK(test, strstr(sched_sys_reply, "goes out on board") == NULL);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_sched_sys_missed_post_is_scheduled_again(ctest_t *test) {
    sched_sys_plan_by_rhythm(test);
    CHECK_EQ_U64(test, sched_sys_due_after(test, SCHED_SYS_RHYTHM_S + 21601u), 0);
    CHECK(test, sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(sched_sys_reply, "goes out now on board") != NULL);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 1u), 1);
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, strstr(sched_sys_reply, "this post was already handed over for sending") != NULL);
    CHECK_EQ_U64(test, sched_sys_due_after(test, 60u), 0);
}

static void t_sched_sys_quiet_day_is_refused(ctest_t *test) {
    editorial_rule_quiet_date quiet = {0};
    sched_sys_setup(test, SCHED_SYS_EVENT_S, 18u);
    sched_sys_approve(test);
    CHECK(test, rules_day_from_ymd(2027, 1, 16, &quiet.local_day));
    CHECK_EQ_I64(test, posting_bench_step(&sched_sys_bench, EDITORIAL_RULE_QUIET_DATE_SET, &quiet, sizeof quiet),
                 EVSTEP_DONE);
    CHECK(test, !sched_sys_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"2027-01-16 12:00\""));
    CHECK(test, strstr(sched_sys_reply, "Saturday, 16 January 2027 is a quiet day for board.") != NULL);
    CHECK_EQ_U64(test, sched_sys_state(), EDITORIAL_POST_APPROVED_STATE);
}

CTEST_SUITE("posting_schedule_system",
            {"rhythm_time_is_sent_once", t_sched_sys_rhythm_time_is_sent_once},
            {"cancelled_event_sends_nothing", t_sched_sys_cancelled_event_sends_nothing},
            {"moved_event_sends_nothing", t_sched_sys_moved_event_sends_nothing},
            {"late_approval_waits", t_sched_sys_late_approval_waits},
            {"missed_post_goes_out_after_a_new_approval", t_sched_sys_missed_post_goes_out_after_a_new_approval},
            {"missed_post_is_scheduled_again", t_sched_sys_missed_post_is_scheduled_again},
            {"channel_off_and_key_unknown", t_sched_sys_channel_off_and_key_unknown},
            {"quiet_day_is_refused", t_sched_sys_quiet_day_is_refused})
