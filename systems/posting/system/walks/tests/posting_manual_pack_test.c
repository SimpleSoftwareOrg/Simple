#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_claims_page.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum {
    MANUAL_PACK_BASE = 0,
    MANUAL_PACK_OFF = 1,
    MANUAL_PACK_DISABLED = 2,
    MANUAL_PACK_PAUSE = 3,
    MANUAL_PACK_NO_KEY = 4,
    MANUAL_PACK_VARIANTS = 5
};

static const char MANUAL_PACK_WHERE_ARGS[] = "{\"event_id\":\"20000000000000000000000000000029\"}";
static const char MANUAL_PACK_DENIED[] =
    "nothing goes out: this channel was set to be worked by hand before it left, and an older text still waits in its pack; "
    "call `manual_skip` for it if nobody posted it, `manual_posted` only if it is online";
static char manual_pack_where[WALK_REPLY];
static char manual_pack_waiting[WALK_REPLY];
static char manual_pack_alerts[WALK_REPLY];
static char manual_pack_show[WALK_REPLY];
static claims_page manual_pack_page;

static bool manual_pack_says(const char *text, const char *words) {
    return strstr(text, words) != NULL;
}

static void manual_pack_capture_tool(ctest_t *test, uint16_t tool, const char *args, char *dest) {
    CHECK(test, approval_kit_tool(test, tool, args));
    (void)snprintf(dest, WALK_REPLY, "%s", approval_kit_reply());
}

static void manual_pack_capture_all(ctest_t *test) {
    manual_pack_capture_tool(test, POSTING_TOOL_WHERE, MANUAL_PACK_WHERE_ARGS, manual_pack_where);
    manual_pack_capture_tool(test, POSTING_TOOL_WAITING, "{}", manual_pack_waiting);
    manual_pack_capture_tool(test, POSTING_TOOL_ALERTS, "{}", manual_pack_alerts);
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    (void)snprintf(manual_pack_show, sizeof manual_pack_show, "%s", approval_kit_reply());
}

static void manual_pack_key_change(ctest_t *test, uint32_t change, bool there) {
    channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC + (int64_t)change, .change = change,
                                  .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .person = 1u,
                                  .action = there ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED, .is_set = there ? 1u : 0u};
    if (there) event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static void manual_pack_set_disabled(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API,
                                        .enabled = 0u, .lang_count = 1u, .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
}

static void manual_pack_set_pause(ctest_t *test) {
    const int64_t due_utc = POSTING_BENCH_START_UTC + (int64_t)approval_kit_bench()->tick_at_s;
    calendar_event_set event = {.start_utc = APPROVAL_KIT_START + 86400, .end_utc = APPROVAL_KIT_START + 90000,
                                .brand = 1u, .status = 1u};
    const e2e_post_spec spec = {.num = 42u, .channel = walk_now()->channel, .mode = 1u, .text = "Other show",
                                .event_after_s = 93600u, .due_utc = due_utc};
    const e2e_answer_spec answer = {.status = 429u, .exchanged = 1u,
        .body = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":100000}}"};
    posting_bench_id(event.event_id, 0x20u, 42u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(approval_kit_bench(), &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
    const uint32_t calls = approval_kit_calls();
    for (uint32_t turn = 0u; turn < 4u && approval_kit_calls() == calls; turn++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1u), EVSTEP_DONE);
    }
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void manual_pack_play(ctest_t *test, uint8_t variant) {
    CHECK(test, walk_play(test, "ZIBmAea"));
    manual_pack_key_change(test, 1u, true);
    CHECK(test, walk_act(test, 'p'));
    if (variant == MANUAL_PACK_OFF) CHECK(test, walk_act(test, 's'));
    else if (variant == MANUAL_PACK_DISABLED) manual_pack_set_disabled(test);
    else if (variant == MANUAL_PACK_PAUSE) manual_pack_set_pause(test);
    else if (variant == MANUAL_PACK_NO_KEY) manual_pack_key_change(test, 2u, false);
}

static bool manual_pack_has_promise(const char *text) {
    static const char *const PROMISES[] = {
        "by itself", "goes out on ", "goes out at ", "goes out now",
        "goes out after ", "goes out by ", "in a moment"
    };
    for (size_t index = 0; index < sizeof PROMISES / sizeof PROMISES[0]; index++) {
        if (manual_pack_says(text, PROMISES[index])) return true;
    }
    return false;
}

static void manual_pack_check_own_waiting(ctest_t *test) {
    static char row[WALK_REPLY];
    char own[WALK_HEX];
    walk_name_post(own);
    for (const char *line = manual_pack_waiting; *line != '\0';) {
        const size_t length = strcspn(line, "\n");
        (void)snprintf(row, sizeof row, "%.*s", (int)length, line);
        if (strstr(row, own) != NULL) CHECK(test, !manual_pack_has_promise(row));
        line += length + (line[length] == '\n' ? 1u : 0u);
    }
}

static void manual_pack_check_no_promise(ctest_t *test) {
    CHECK(test, !manual_pack_has_promise(manual_pack_where));
    manual_pack_check_own_waiting(test);
    CHECK(test, !manual_pack_has_promise(manual_pack_alerts));
    CHECK(test, !manual_pack_has_promise(manual_pack_show));
}

static void manual_pack_check_answers(ctest_t *test, uint8_t variant) {
    if (variant == MANUAL_PACK_PAUSE) {
        CHECK(test, manual_pack_says(manual_pack_where, "waits, the channel asked for a pause"));
        CHECK(test, manual_pack_says(manual_pack_show, "state: waits, the channel asked for a pause\n"));
    } else {
        CHECK(test, manual_pack_says(manual_pack_where, "state=due"));
        CHECK(test, manual_pack_says(manual_pack_show, "state: scheduled\n"));
    }
    CHECK(test, manual_pack_says(manual_pack_where, MANUAL_PACK_DENIED));
    CHECK(test, manual_pack_says(manual_pack_show, MANUAL_PACK_DENIED));
    CHECK(test, manual_pack_says(manual_pack_alerts, "alert kind=manual_pack "));
    CHECK(test, manual_pack_says(manual_pack_alerts, "action=manual_skip pub_id="));
    manual_pack_check_no_promise(test);
}

static void manual_pack_check_no_old_step(ctest_t *test) {
    CHECK(test, !manual_pack_says(manual_pack_alerts, "action=manual_posted"));
    CHECK(test, !manual_pack_says(manual_pack_waiting, "action=manual_posted"));
}

static void manual_pack_case(ctest_t *test, uint8_t variant) {
    manual_pack_play(test, variant);
    manual_pack_capture_all(test);
    manual_pack_check_answers(test, variant);
    manual_pack_check_no_old_step(test);
}

static void t_an_open_pack_under_a_newer_text_is_not_promised(ctest_t *test) {
    manual_pack_case(test, MANUAL_PACK_BASE);
}

static void t_an_open_pack_while_publishing_is_off_is_not_promised(ctest_t *test) {
    manual_pack_case(test, MANUAL_PACK_OFF);
}

static void t_an_open_pack_on_a_disabled_channel_is_not_promised(ctest_t *test) {
    manual_pack_case(test, MANUAL_PACK_DISABLED);
}

static void t_an_open_pack_during_a_pause_is_not_promised(ctest_t *test) {
    manual_pack_case(test, MANUAL_PACK_PAUSE);
}

static void t_an_open_pack_without_a_key_is_not_promised(ctest_t *test) {
    manual_pack_case(test, MANUAL_PACK_NO_KEY);
}

static void t_every_setting_of_the_open_pack_agrees(ctest_t *test) {
    for (uint8_t variant = MANUAL_PACK_BASE; variant < MANUAL_PACK_VARIANTS; variant++) {
        manual_pack_case(test, variant);
    }
}

static void t_a_waiting_pack_is_never_called_a_lost_answer(ctest_t *test) {
    CHECK(test, walk_play(test, "ZIBmAea"));
    walk_settle(test);
    manual_pack_capture_all(test);
    CHECK(test, manual_pack_says(manual_pack_waiting, "action=manual_skip do=the post has a newer text, do not post this one"));
    CHECK(test, manual_pack_says(manual_pack_waiting, "settle the older text first, its row in waiting says how; then plan this one"));
    CHECK(test, manual_pack_says(manual_pack_show, "not settled: an older text of this post still waits in its pack"));
    CHECK(test, !manual_pack_says(manual_pack_waiting, "still looking") && !manual_pack_says(manual_pack_show, "answer was lost"));
    manual_pack_check_no_old_step(test);
}

static void t_the_older_pack_left_out_lets_the_new_text_go(ctest_t *test) {
    CHECK(test, walk_play(test, "ZIBmAea"));
    manual_pack_key_change(test, 1u, true);
    walk_settle(test);
    CHECK(test, !walk_act(test, 'p') && approval_kit_says("an older text of this post still waits in its pack"));
    CHECK(test, walk_take_named(test, "manual_skip"));
    walk_settle(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    CHECK(test, walk_act(test, 'p'));
    walk_settle(test);
    CHECK_EQ_U64(test, walk_online(), 1u);
}

static void t_a_yes_over_an_open_pack_says_it(ctest_t *test) {
    CHECK(test, walk_play(test, "ZIBmAe"));
    CHECK(test, walk_act(test, 'v') && walk_act(test, 'b'));
    CHECK(test, approval_kit_says("as things stand, nothing goes out: ") && approval_kit_says("an older text still waits in its pack"));
}

static void manual_pack_check_names_no_pack(ctest_t *test) {
    CHECK(test, !manual_pack_says(manual_pack_where, "in its pack") && !manual_pack_says(manual_pack_show, "in its pack"));
    CHECK(test, !manual_pack_says(manual_pack_waiting, "manual_skip") && !manual_pack_says(manual_pack_alerts, "manual_skip"));
}

static void t_a_change_of_an_online_post_is_never_called_a_pack(ctest_t *test) {
    static const char *const STORIES[] = {"leaeI", "leaJI", "leaIAe", "leaIme"};
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, walk_act(test, 'v') && walk_act(test, 'b'));
        CHECK(test, !approval_kit_says("in its pack") && !approval_kit_says("manual_skip"));
        manual_pack_capture_all(test);
        manual_pack_check_names_no_pack(test);
    }
}

static void t_after_the_event_only_the_pack_is_left(ctest_t *test) {
    CHECK(test, walk_play(test, "ZIBmAeaO"));
    manual_pack_capture_all(test);
    CHECK(test, !manual_pack_says(manual_pack_where, "nothing to do") && !manual_pack_says(manual_pack_show, "nothing to do"));
    CHECK(test, manual_pack_says(manual_pack_where, "do=only the older text in its pack is left"));
}

static void t_a_text_that_was_handed_over_is_not_promised_in_between(ctest_t *test) {
    static const char *const STORIES[] = {"Is", "sI"};
    static const uint32_t PASS_S[] = {0u, 5u, 5u, 5u};
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        for (size_t look = 0u; look < sizeof PASS_S / sizeof PASS_S[0]; look++) {
            walk_pass(PASS_S[look]);
            manual_pack_capture_all(test);
            CHECK(test, !manual_pack_says(manual_pack_waiting, "switch_set") && !manual_pack_says(manual_pack_alerts, "switch_set"));
            CHECK(test, !manual_pack_says(manual_pack_waiting, "action=withdraw"));
            manual_pack_check_no_promise(test);
        }
        walk_pass(60u);
        manual_pack_capture_all(test);
        CHECK(test, manual_pack_says(manual_pack_alerts, "do=post it there by hand, show has the text and the pictures"));
    }
}

static void t_the_page_does_not_promise(ctest_t *test) {
    manual_pack_play(test, MANUAL_PACK_BASE);
    CHECK(test, claims_read(&manual_pack_page));
    CHECK_EQ_U64(test, manual_pack_page.kind, CLAIMS_NOTHING_BY_ITSELF);
    CHECK_EQ_STR(test, manual_pack_page.label, "Planned for");
    CHECK(test, strstr(manual_pack_page.held, "Does not go out: ") != NULL);
    CHECK(test, strstr(manual_pack_page.held, "worked by hand before it left") != NULL);
    CHECK(test, strstr(manual_pack_page.held, "alerts") == NULL);
}

CTEST_SUITE("posting_manual_pack",
            {"the_older_pack_left_out_lets_the_new_text_go", t_the_older_pack_left_out_lets_the_new_text_go},
            {"a_waiting_pack_is_never_called_a_lost_answer", t_a_waiting_pack_is_never_called_a_lost_answer},
            {"a_yes_over_an_open_pack_says_it", t_a_yes_over_an_open_pack_says_it},
            {"a_change_of_an_online_post_is_never_called_a_pack", t_a_change_of_an_online_post_is_never_called_a_pack},
            {"after_the_event_only_the_pack_is_left", t_after_the_event_only_the_pack_is_left},
            {"a_text_that_was_handed_over_is_not_promised_in_between", t_a_text_that_was_handed_over_is_not_promised_in_between},
            {"the_page_does_not_promise", t_the_page_does_not_promise},
            {"an_open_pack_under_a_newer_text_is_not_promised", t_an_open_pack_under_a_newer_text_is_not_promised},
            {"an_open_pack_while_publishing_is_off_is_not_promised", t_an_open_pack_while_publishing_is_off_is_not_promised},
            {"an_open_pack_on_a_disabled_channel_is_not_promised", t_an_open_pack_on_a_disabled_channel_is_not_promised},
            {"an_open_pack_during_a_pause_is_not_promised", t_an_open_pack_during_a_pause_is_not_promised},
            {"an_open_pack_without_a_key_is_not_promised", t_an_open_pack_without_a_key_is_not_promised},
            {"every_setting_of_the_open_pack_agrees", t_every_setting_of_the_open_pack_agrees})
