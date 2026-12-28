#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/stands_now/stands_now.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
enum {
    STANDS_SYS_BOT = 1,
    STANDS_SYS_OTHER_EVENT = 42,
    STANDS_SYS_DUE_S = 3600,
    STANDS_SYS_SOON_S = 600,
    STANDS_SYS_PAUSE_S = 3600,
    STANDS_SYS_LONG_LIMIT_S = 21600,
    STANDS_SYS_SHORT_LIMIT_S = 600,
    STANDS_SYS_CAN = 3, STANDS_SYS_CAN_DEL = 1
};

static const char STANDS_SYS_DUE_TEXT[] = "Friday, 15 January 2027 at 11:00";
static const char STANDS_SYS_PAUSE_TEXT[] = "Friday, 15 January 2027 at 11:03";
static char stands_sys_hash[65];

static void stands_sys_note_hash(ctest_t *test) {
    const char *found;
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    memcpy(stands_sys_hash, found + 14u, 64u);
    stands_sys_hash[64] = '\0';
}

static void stands_sys_check_hash(ctest_t *test) {
    const char *found;
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK(test, memcmp(found + 14u, stands_sys_hash, 64u) == 0);
}

static void stands_sys_set_limit(ctest_t *test, uint32_t limit_s) {
    const editorial_missed_limit_set limit = {.limit_s = limit_s};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit),
                 EVSTEP_DONE);
}

static void stands_sys_channel(ctest_t *test, uint8_t mode, uint8_t enabled, uint16_t max_chars) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_desc) + 4u];
    const editorial_channel_set item = {.channel = STANDS_SYS_BOT, .mode = mode, .enabled = enabled,
                                        .lang_count = 1u, .name_bytes = 4u};
    const uint32_t limit = max_chars != 0u ? max_chars : 2200u;
    const editorial_channel_desc desc = {
        .text_max_chars = limit, .caption_max_chars = max_chars != 0u ? max_chars : 1024u,
        .image_max_bytes = 5242880u, .sched_min_s = 0u, .sched_max_s = 86400u,
        .flags = STANDS_SYS_CAN, .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 4u,
        .channel = STANDS_SYS_BOT, .mode = mode, .outcome_class = 2u, .service = STANDS_SYS_BOT,
        .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS,
        .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 4u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room),
                 EVSTEP_DONE);
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room,
                                          (uint32_t)(sizeof item + 4u)), EVSTEP_DONE);
}

static void stands_sys_clear_place(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_route_ids_set) + 64u];
    const size_t base_len = strlen(APPROVAL_KIT_BASE);
    const editorial_route_ids_set ids = {.channel = STANDS_SYS_BOT, .id_count = 1u,
                                         .kinds = {EDITORIAL_ROUTE_ID_OTHER}, .len_0 = (uint8_t)base_len};
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, APPROVAL_KIT_BASE, base_len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_IDS_SET, room,
                                          (uint32_t)(sizeof ids + base_len)), EVSTEP_DONE);
}

static void stands_sys_plan_post_opt(ctest_t *test, int64_t start_s, int64_t due_s, bool no_place) {
    static const char *const NAMES[1] = {"poster"};
    const e2e_post_spec spec = {.num = APPROVAL_KIT_EVENT, .channel = STANDS_SYS_BOT, .mode = 1u,
                                .has_image = 1u, .image_count = 1u, .variants = NAMES,
                                .text = "Come and dance", .event_after_s = (uint32_t)start_s,
                                .due_utc = POSTING_BENCH_START_UTC + due_s};
    approval_kit_open(test, STANDS_SYS_BOT, STANDS_SYS_CAN);
    stands_sys_channel(test, EDITORIAL_MODE_API, 1u, 0u);
    if (no_place) stands_sys_clear_place(test);
    if (start_s != 7200) approval_kit_event(test, POSTING_BENCH_START_UTC + start_s, 1u);
    stands_sys_set_limit(test, STANDS_SYS_LONG_LIMIT_S);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    stands_sys_note_hash(test);
}

static void stands_sys_plan_post(ctest_t *test, int64_t start_s, int64_t due_s) {
    stands_sys_plan_post_opt(test, start_s, due_s, false);
}

static void stands_sys_other_call(ctest_t *test, uint16_t status, const char *body) {
    const int64_t due_utc = POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s + 10;
    calendar_event_set event = {.start_utc = APPROVAL_KIT_START + 86400, .end_utc = APPROVAL_KIT_START + 90000,
                                .brand = 1u, .status = 1u};
    const e2e_post_spec spec = {.num = STANDS_SYS_OTHER_EVENT, .channel = STANDS_SYS_BOT, .mode = 1u,
                                .has_image = 0u, .text = "Other show", .event_after_s = 93600u,
                                .due_utc = due_utc};
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = body};
    posting_bench_id(event.event_id, 0x20u, STANDS_SYS_OTHER_EVENT);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                            &event, sizeof event), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 20u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void stands_sys_halt(ctest_t *test) {
    stands_sys_other_call(test, 401u, "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}");
}

static void stands_sys_pause(ctest_t *test, uint32_t retry_s) {
    char body[128];
    (void)snprintf(body, sizeof body,
                   "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\","
                   "\"parameters\":{\"retry_after\":%u}}", retry_s);
    stands_sys_other_call(test, 429u, body);
}

static void stands_sys_check_both(ctest_t *test, const char *sentence) {
    static char expected_show[384];
    static char expected_where[384];
    (void)snprintf(expected_show, sizeof expected_show, "state: scheduled\nas things stand: %s\n", sentence);
    (void)snprintf(expected_where, sizeof expected_where, " as_things_stand=%s channel=", sentence);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(expected_show));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE,
                                  "{\"event_id\":\"20000000000000000000000000000029\"}"));
    CHECK(test, approval_kit_says(expected_where));
}

static void stands_sys_check_none(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, !approval_kit_says("as things stand:"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE,
                                  "{\"event_id\":\"20000000000000000000000000000029\"}"));
    CHECK(test, !approval_kit_says("as_things_stand="));
}

static void stands_sys_pass(ctest_t *test, uint32_t seconds) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
}

static void stands_sys_answer_other_if_open(ctest_t *test, uint32_t calls_before) {
    const e2e_answer_spec ok_body = {.status = 200u, .exchanged = 1u,
                                     .body = "{\"ok\":true,\"result\":{\"message_id\":99}}"};
    if (approval_kit_calls() > calls_before) {
        CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &ok_body), EVSTEP_DONE);
        e2e_drain_editorial(approval_kit_bench(), 3);
    }
}

static void stands_sys_quiet(ctest_t *test, uint16_t kind) {
    editorial_rule_quiet_date quiet = {0};
    CHECK(test, rules_day_from_ymd(2027, 1, 15, &quiet.local_day));
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, &quiet, sizeof quiet), EVSTEP_DONE);
}

static void stands_sys_check_replay(ctest_t *test, const char *sentence) {
    approval_kit_restart(test);
    stands_sys_check_both(test, sentence);
}

static void stands_sys_verify_hold_and_send(ctest_t *test, const char *sentence, void (*repair)(ctest_t *)) {
    const uint32_t calls_before = approval_kit_calls();
    stands_sys_check_hash(test);
    stands_sys_check_both(test, sentence);
    stands_sys_check_replay(test, sentence);
    stands_sys_pass(test, STANDS_SYS_DUE_S + 60u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
    repair(test);
    stands_sys_pass(test, 10u);
    CHECK(test, approval_kit_calls() > calls_before);
}

static void stands_sys_repair_switch(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), STANDS_SYS_BOT, 1u), EVSTEP_DONE);
}

static void stands_sys_repair_enabled(ctest_t *test) {
    stands_sys_channel(test, EDITORIAL_MODE_API, 1u, 0u);
    stands_sys_repair_switch(test);
}

static void stands_sys_repair_place(ctest_t *test) {
    approval_kit_address(test, APPROVAL_KIT_BASE);
}

static void stands_sys_repair_quiet(ctest_t *test) {
    stands_sys_quiet(test, EDITORIAL_RULE_QUIET_DATE_REMOVED);
}

static void stands_sys_repair_length(ctest_t *test) {
    stands_sys_channel(test, EDITORIAL_MODE_API, 1u, 4096u);
}

static void t_switched_off_holds_then_sends(ctest_t *test) {
    static char sentence[256];
    (void)snprintf(sentence, sizeof sentence,
                   "nothing goes out while publishing is switched off; "
                   "when it is switched on in time, it goes out by itself on %s", STANDS_SYS_DUE_TEXT);
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), STANDS_SYS_BOT, 0u), EVSTEP_DONE);
    stands_sys_verify_hold_and_send(test, sentence, stands_sys_repair_switch);
}

static void t_disabled_holds_then_sends(ctest_t *test) {
    static char sentence[256];
    (void)snprintf(sentence, sizeof sentence,
                   "nothing goes out while this channel is switched off in its settings; "
                   "when it is switched on in time, it goes out by itself on %s", STANDS_SYS_DUE_TEXT);
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    stands_sys_channel(test, EDITORIAL_MODE_API, 0u, 0u);
    stands_sys_verify_hold_and_send(test, sentence, stands_sys_repair_enabled);
}

static void t_stopped_holds_then_sends(ctest_t *test) {
    static char sentence[256];
    (void)snprintf(sentence, sizeof sentence,
                   "nothing goes out while this channel is stopped, `alerts` says why; "
                   "when it runs again in time, it goes out by itself on %s", STANDS_SYS_DUE_TEXT);
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    stands_sys_halt(test);
    stands_sys_verify_hold_and_send(test, sentence, stands_sys_repair_switch);
}

static void t_no_place_holds_then_sends(ctest_t *test) {
    static char sentence[256];
    (void)snprintf(sentence, sizeof sentence,
                   "nothing goes out while no place is set for this post, `route_ids_set` sets one; "
                   "when that is done in time, it goes out by itself on %s", STANDS_SYS_DUE_TEXT);
    stands_sys_plan_post_opt(test, 7200, STANDS_SYS_DUE_S, true);
    stands_sys_verify_hold_and_send(test, sentence, stands_sys_repair_place);
}

static void t_quiet_day_holds_then_sends(ctest_t *test) {
    static const char sentence[] =
        "nothing goes out: its day became a quiet day after its time was set, so it does not go out on that day";
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    stands_sys_quiet(test, EDITORIAL_RULE_QUIET_DATE_SET);
    stands_sys_verify_hold_and_send(test, sentence, stands_sys_repair_quiet);
}

static void t_text_too_long_shows_and_hash_unchanged(ctest_t *test) {
    static const char sentence[] =
        "nothing goes out: the text is longer than this channel takes now; "
        "call `withdraw`, then `edit` with a shorter text, then `approve` and `schedule`";
    const uint32_t calls_before = approval_kit_calls();
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    stands_sys_channel(test, EDITORIAL_MODE_API, 1u, 3u);
    stands_sys_check_hash(test);
    stands_sys_check_both(test, sentence);
    stands_sys_check_replay(test, sentence);
    stands_sys_pass(test, STANDS_SYS_DUE_S + 60u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
    stands_sys_repair_length(test);
    stands_sys_check_none(test);
}

static void stands_sys_pass_until_call(ctest_t *test, uint32_t calls_before) {
    for (uint32_t turn = 0u; turn < 120u; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 60u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 60u), EVSTEP_DONE);
        if (approval_kit_calls() > calls_before) return;
    }
}

static void t_pause_later_than_planned_sends_after_pause(ctest_t *test) {
    static char sentence[256];
    uint32_t calls_before;
    (void)snprintf(sentence, sizeof sentence,
                   "it goes out later than planned: this channel asked for a pause until %s", STANDS_SYS_PAUSE_TEXT);
    stands_sys_plan_post(test, 7200, STANDS_SYS_SOON_S);
    stands_sys_pause(test, 7200u);
    calls_before = approval_kit_calls();
    stands_sys_check_hash(test);
    stands_sys_check_both(test, sentence);
    stands_sys_pass(test, STANDS_SYS_SOON_S + 60u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
    stands_sys_pass(test, STANDS_SYS_PAUSE_S);
    stands_sys_answer_other_if_open(test, calls_before);
    stands_sys_pass_until_call(test, calls_before);
    CHECK(test, approval_kit_calls() > calls_before);
}

static void t_pause_over_limit_never_sends(ctest_t *test) {
    static char sentence[256];
    uint32_t calls_before;
    (void)snprintf(sentence, sizeof sentence,
                   "nothing goes out for it: this channel asked for a pause until %s, "
                   "and that is too late for this post", STANDS_SYS_PAUSE_TEXT);
    stands_sys_plan_post(test, 7200, STANDS_SYS_SOON_S);
    stands_sys_set_limit(test, STANDS_SYS_SHORT_LIMIT_S);
    stands_sys_pause(test, STANDS_SYS_PAUSE_S);
    calls_before = approval_kit_calls();
    stands_sys_check_both(test, sentence);
    stands_sys_pass(test, STANDS_SYS_PAUSE_S + 600u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
}

static void t_pause_past_event_start_never_sends(ctest_t *test) {
    static char sentence[256];
    uint32_t calls_before;
    (void)snprintf(sentence, sizeof sentence,
                   "nothing goes out for it: this channel asked for a pause until %s, "
                   "and that is too late for this post", STANDS_SYS_PAUSE_TEXT);
    stands_sys_plan_post(test, 1800, STANDS_SYS_SOON_S);
    stands_sys_pause(test, STANDS_SYS_PAUSE_S);
    calls_before = approval_kit_calls();
    stands_sys_check_both(test, sentence);
    stands_sys_pass(test, STANDS_SYS_PAUSE_S + 600u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
}

static void t_pause_before_due_writes_nothing_and_sends_on_time(ctest_t *test) {
    uint32_t calls_before;
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    stands_sys_pause(test, 300u);
    calls_before = approval_kit_calls();
    stands_sys_check_none(test);
    stands_sys_pass(test, 360u);
    stands_sys_answer_other_if_open(test, calls_before);
    calls_before = approval_kit_calls();
    stands_sys_pass(test, STANDS_SYS_DUE_S);
    stands_sys_pass_until_call(test, calls_before);
    CHECK(test, approval_kit_calls() > calls_before);
}

static void t_manual_and_desk_say_person_and_send_nothing(ctest_t *test) {
    static const char sentence[] =
        "this channel is not posted through its API, so somebody has to put it up there";
    static const uint8_t MODES[2] = {EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK};
    for (uint32_t idx = 0u; idx < 2u; idx++) {
        uint32_t calls_before;
        stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
        stands_sys_channel(test, MODES[idx], 1u, 0u);
        calls_before = approval_kit_calls();
        stands_sys_check_hash(test);
        stands_sys_check_both(test, sentence);
        stands_sys_pass(test, STANDS_SYS_DUE_S + 60u);
        CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, approval_kit_says("alerts: "));
    }
}

static void t_two_reasons_keep_goes_out_order(ctest_t *test) {
    static char first_line[256];
    static char second_line[256];
    (void)snprintf(first_line, sizeof first_line,
                   "nothing goes out while this channel is switched off in its settings; "
                   "when it is switched on in time, it goes out by itself on %s", STANDS_SYS_DUE_TEXT);
    (void)snprintf(second_line, sizeof second_line,
                   "nothing goes out while publishing is switched off; "
                   "when it is switched on in time, it goes out by itself on %s", STANDS_SYS_DUE_TEXT);
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), STANDS_SYS_BOT, 0u), EVSTEP_DONE);
    stands_sys_channel(test, EDITORIAL_MODE_API, 0u, 0u);
    stands_sys_check_both(test, first_line);
    stands_sys_channel(test, EDITORIAL_MODE_API, 1u, 0u);
    stands_sys_check_both(test, second_line);
}

static void stands_sys_open_for_schedule(ctest_t *test) {
    approval_kit_open(test, STANDS_SYS_BOT, STANDS_SYS_CAN);
    approval_kit_draft(test, STANDS_SYS_BOT);
    CHECK(test, approval_kit_approve(test));
}

static void t_schedule_names_off_and_stopped(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)(POSTING_BENCH_START_UTC + STANDS_SYS_DUE_S));
    stands_sys_open_for_schedule(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), STANDS_SYS_BOT, 0u), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    CHECK(test, approval_kit_says(", but as things stand it will not go out: nothing goes out while publishing is switched off; "
                                  "when it is switched on in time, it goes out by itself at that time."));
    stands_sys_open_for_schedule(test);
    stands_sys_halt(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    CHECK(test, approval_kit_says(", but as things stand it will not go out: nothing goes out while this channel is stopped, "
                                  "`alerts` says why; when it runs again in time, it goes out by itself at that time."));
}

static void t_schedule_adds_nothing_for_hand_no_place_and_healthy(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)(POSTING_BENCH_START_UTC + STANDS_SYS_DUE_S));
    stands_sys_open_for_schedule(test);
    stands_sys_channel(test, EDITORIAL_MODE_MANUAL, 1u, 0u);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    CHECK(test, !approval_kit_says("As things stand"));
    approval_kit_open(test, STANDS_SYS_BOT, STANDS_SYS_CAN);
    stands_sys_clear_place(test);
    approval_kit_draft(test, STANDS_SYS_BOT);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    CHECK(test, !approval_kit_says("As things stand"));
    stands_sys_open_for_schedule(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    CHECK(test, !approval_kit_says("As things stand"));
}

static void t_healthy_post_and_unknown_key_stay_clean(ctest_t *test) {
    stands_sys_plan_post(test, 7200, STANDS_SYS_DUE_S);
    stands_sys_check_none(test);
}

static uint32_t stands_sys_rand(uint64_t *seed) {
    *seed = *seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)(*seed >> 32);
}

static void stands_sys_gen_channel(ctest_t *test, uint32_t bits) {
    const uint8_t mode = (bits % 6u) != 0u ? EDITORIAL_MODE_API : ((bits & 1u) != 0u ? EDITORIAL_MODE_DESK : EDITORIAL_MODE_MANUAL);
    stands_sys_channel(test, mode, ((bits >> 3) & 3u) != 0u ? 1u : 0u, ((bits >> 5) & 7u) == 0u ? 3u : 0u);
}

static void stands_sys_gen_holds(ctest_t *test, uint32_t bits, bool no_place) {
    const uint32_t pause_mode = (bits >> 8) & 3u;
    if (!no_place && ((bits >> 15) & 7u) == 0u) stands_sys_halt(test);
    else if (!no_place && pause_mode == 1u) stands_sys_pause(test, 300u);
    else if (!no_place && pause_mode == 2u) {
        stands_sys_set_limit(test, (bits & 2u) != 0u ? STANDS_SYS_SHORT_LIMIT_S : STANDS_SYS_LONG_LIMIT_S);
        stands_sys_pause(test, (bits & 4u) != 0u ? STANDS_SYS_PAUSE_S : 7200u);
    }
    stands_sys_gen_channel(test, bits);
}

static void stands_sys_gen_apply(ctest_t *test, uint32_t bits) {
    const uint32_t pause_mode = (bits >> 8) & 3u;
    const bool no_place = ((bits >> 18) & 7u) == 0u;
    stands_sys_plan_post_opt(test, 7200, pause_mode == 2u ? STANDS_SYS_SOON_S : STANDS_SYS_DUE_S, no_place);
    stands_sys_gen_holds(test, bits, no_place);
    if (((bits >> 13) & 3u) == 0u) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), STANDS_SYS_BOT, 0u), EVSTEP_DONE);
    if (((bits >> 21) & 7u) == 0u) stands_sys_quiet(test, EDITORIAL_RULE_QUIET_DATE_SET);
}

static void stands_sys_gen_verify(ctest_t *test, uint32_t bits) {
    const uint32_t pause_mode = (bits >> 8) & 3u;
    const uint32_t calls_before = approval_kit_calls();
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    const bool says_none = !approval_kit_says("as things stand:");
    const bool says_later = approval_kit_says("it goes out later than planned:");
    const bool says_stop = approval_kit_says("nothing goes out") || approval_kit_says("somebody has to put it up there");
    if (pause_mode == 1u) {
        stands_sys_pass(test, 360u);
        stands_sys_answer_other_if_open(test, calls_before);
        stands_sys_pass(test, STANDS_SYS_DUE_S);
        stands_sys_pass_until_call(test, calls_before + 1u);
    } else stands_sys_pass(test, pause_mode == 2u ? STANDS_SYS_SOON_S + 60u : STANDS_SYS_DUE_S + 60u);
    if (says_later) {
        CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
        stands_sys_pass(test, 3600u);
        stands_sys_answer_other_if_open(test, calls_before);
        stands_sys_pass_until_call(test, calls_before);
        CHECK(test, approval_kit_calls() > calls_before);
    } else if (says_stop) CHECK_EQ_U64(test, approval_kit_calls(), calls_before);
    else if (says_none) CHECK(test, approval_kit_calls() > calls_before);
}

static void stands_sys_gen_steps(ctest_t *test, uint32_t from, uint32_t end) {
    uint64_t seed = 0x51A4D501ULL;
    for (uint32_t step = 0u; step < end; step++) {
        const uint32_t bits = stands_sys_rand(&seed);
        if (step < from) continue;
        stands_sys_gen_apply(test, bits);
        stands_sys_gen_verify(test, bits);
    }
}
static void t_generated_truth_sample(ctest_t *test) { stands_sys_gen_steps(test, 0u, 25u); }
static void t_generated_truth_rest(ctest_t *test) { stands_sys_gen_steps(test, 25u, 50u); }

CTEST_SUITE("posting_stands_now_system",
            {"switched_off_holds_then_sends", t_switched_off_holds_then_sends},
            {"disabled_holds_then_sends", t_disabled_holds_then_sends},
            {"stopped_holds_then_sends", t_stopped_holds_then_sends},
            {"no_place_holds_then_sends", t_no_place_holds_then_sends},
            {"quiet_day_holds_then_sends", t_quiet_day_holds_then_sends},
            {"text_too_long_shows_and_hash_unchanged", t_text_too_long_shows_and_hash_unchanged},
            {"pause_later_than_planned_sends_after_pause", t_pause_later_than_planned_sends_after_pause},
            {"pause_over_limit_never_sends", t_pause_over_limit_never_sends},
            {"pause_past_event_start_never_sends", t_pause_past_event_start_never_sends},
            {"pause_before_due_writes_nothing_and_sends_on_time", t_pause_before_due_writes_nothing_and_sends_on_time},
            {"manual_and_desk_say_person_and_send_nothing", t_manual_and_desk_say_person_and_send_nothing},
            {"two_reasons_keep_goes_out_order", t_two_reasons_keep_goes_out_order},
            {"schedule_names_off_and_stopped", t_schedule_names_off_and_stopped},
            {"schedule_adds_nothing_for_hand_no_place_and_healthy", t_schedule_adds_nothing_for_hand_no_place_and_healthy},
            {"healthy_post_and_unknown_key_stay_clean", t_healthy_post_and_unknown_key_stay_clean},
            {"generated_truth_sample", t_generated_truth_sample},
            {"generated_truth_rest", t_generated_truth_rest})
