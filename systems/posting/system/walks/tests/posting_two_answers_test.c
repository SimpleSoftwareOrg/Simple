#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum {
    TWO_ANSWERS_BASE = 0,
    TWO_ANSWERS_OFF = 1,
    TWO_ANSWERS_DISABLED = 2,
    TWO_ANSWERS_PAUSE = 3,
    TWO_ANSWERS_NO_KEY = 4,
    TWO_ANSWERS_VARIANTS = 4
};

static const char TWO_ANSWERS_WHERE_ARGS[] = "{\"event_id\":\"20000000000000000000000000000029\"}";
static char two_answers_where[WALK_REPLY];
static char two_answers_waiting[WALK_REPLY];
static char two_answers_alerts[WALK_REPLY];
static char two_answers_show[WALK_REPLY];

static bool two_answers_says(const char *text, const char *words) {
    return strstr(text, words) != NULL;
}

static void two_answers_capture_tool(ctest_t *test, uint16_t tool, const char *args, char *dest) {
    CHECK(test, approval_kit_tool(test, tool, args));
    (void)snprintf(dest, WALK_REPLY, "%s", approval_kit_reply());
}

static void two_answers_capture_all(ctest_t *test) {
    two_answers_capture_tool(test, POSTING_TOOL_WHERE, TWO_ANSWERS_WHERE_ARGS, two_answers_where);
    two_answers_capture_tool(test, POSTING_TOOL_WAITING, "{}", two_answers_waiting);
    two_answers_capture_tool(test, POSTING_TOOL_ALERTS, "{}", two_answers_alerts);
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    (void)snprintf(two_answers_show, sizeof two_answers_show, "%s", approval_kit_reply());
}

static void two_answers_set_disabled(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API,
                                        .enabled = 0u, .lang_count = 1u, .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
}

static void two_answers_key_change(ctest_t *test, uint32_t change, bool there) {
    channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC + (int64_t)change, .change = change,
                                  .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .person = 1u,
                                  .action = there ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED,
                                  .is_set = there ? 1u : 0u};
    if (there) event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static void two_answers_apply_variant(ctest_t *test, uint8_t variant) {
    if (variant == TWO_ANSWERS_OFF) CHECK(test, walk_act(test, 's'));
    else if (variant == TWO_ANSWERS_DISABLED) two_answers_set_disabled(test);
    else if (variant == TWO_ANSWERS_NO_KEY) {
        two_answers_key_change(test, 1u, true);
        two_answers_key_change(test, 2u, false);
    }
}

static bool two_answers_has_promise(const char *text) {
    static const char *const PROMISES[] = {
        "by itself", "goes out on ", "goes out at ", "goes out now",
        "goes out after ", "goes out by ", "in a moment"
    };
    for (size_t index = 0; index < sizeof PROMISES / sizeof PROMISES[0]; index++) {
        if (two_answers_says(text, PROMISES[index])) return true;
    }
    return false;
}

static void two_answers_check_no_promise(ctest_t *test) {
    CHECK(test, !two_answers_has_promise(two_answers_where));
    CHECK(test, !two_answers_has_promise(two_answers_waiting));
    CHECK(test, !two_answers_has_promise(two_answers_alerts));
    CHECK(test, !two_answers_has_promise(two_answers_show));
}

static void two_answers_check_left(ctest_t *test) {
    CHECK(test, two_answers_says(two_answers_where, "state=due"));
    CHECK(test, two_answers_says(two_answers_waiting, "waiting: 0\n"));
    CHECK(test, two_answers_says(two_answers_alerts, "alerts: 0 "));
    CHECK(test, two_answers_says(two_answers_show, "state: due"));
    CHECK(test, !two_answers_says(two_answers_where, "waits"));
    CHECK(test, !two_answers_says(two_answers_show, "waits"));
}

static void two_answers_correction_left(ctest_t *test, uint8_t variant) {
    CHECK(test, walk_play(test, "leac"));
    two_answers_apply_variant(test, variant);
    two_answers_capture_all(test);
    two_answers_check_left(test);
    two_answers_check_no_promise(test);
}

static void two_answers_check_lost(ctest_t *test) {
    CHECK(test, two_answers_says(two_answers_where, "state=waits_person"));
    CHECK(test, two_answers_says(two_answers_waiting, "state=waits_person action=resolve"));
    CHECK(test, two_answers_says(two_answers_alerts, "alert kind=pub_wait"));
    CHECK(test, two_answers_says(two_answers_show, "state: waits_person"));
    CHECK(test, !two_answers_says(two_answers_waiting, "switched off"));
    CHECK(test, !two_answers_says(two_answers_waiting, "disabled"));
}

static void two_answers_lost_correction(ctest_t *test, uint8_t variant) {
    CHECK(test, walk_play(test, "leax"));
    two_answers_apply_variant(test, variant);
    two_answers_capture_all(test);
    two_answers_check_lost(test);
}

static void two_answers_correction_paused(ctest_t *test) {
    CHECK(test, walk_play(test, "leac^"));
    two_answers_capture_all(test);
    CHECK(test, two_answers_says(two_answers_where, "waits, the channel asked for a pause"));
    CHECK(test, two_answers_says(two_answers_waiting, "waits, the channel asked for a pause"));
    CHECK(test, two_answers_says(two_answers_waiting, "sends the new text by itself after the pause"));
    CHECK(test, two_answers_says(two_answers_show, "state: waits, the channel asked for a pause"));
    CHECK(test, !two_answers_says(two_answers_where, "switched off"));
}

static void two_answers_check_stale_sentence(ctest_t *test) {
    static const char SENTENCE[] = "this text is out of date; call `edit`, then `approve`";
    CHECK(test, two_answers_says(two_answers_where, SENTENCE));
    CHECK(test, two_answers_says(two_answers_show, SENTENCE));
    CHECK(test, !two_answers_says(two_answers_where, "alerts` says in a moment"));
    CHECK(test, !two_answers_says(two_answers_show, "alerts` says in a moment"));
}

static void two_answers_handed_stale(ctest_t *test, uint8_t variant) {
    if (variant == TWO_ANSWERS_PAUSE) CHECK(test, walk_play(test, "hlea^IAm"));
    else {
        CHECK(test, walk_play(test, "hleaIAm"));
        two_answers_apply_variant(test, variant);
    }
    two_answers_capture_all(test);
    two_answers_check_stale_sentence(test);
    two_answers_check_no_promise(test);
}

static void t_a_correction_that_left_is_not_said_to_wait(ctest_t *test) {
    two_answers_correction_left(test, TWO_ANSWERS_BASE);
}

static void t_a_correction_that_left_with_publishing_off_is_not_said_to_wait(ctest_t *test) {
    two_answers_correction_left(test, TWO_ANSWERS_OFF);
}

static void t_a_correction_that_left_on_a_disabled_channel_is_not_said_to_wait(ctest_t *test) {
    two_answers_correction_left(test, TWO_ANSWERS_DISABLED);
}

static void t_a_correction_that_left_during_a_pause_is_not_said_to_wait(ctest_t *test) {
    two_answers_correction_paused(test);
}

static void t_a_correction_that_left_without_a_key_is_not_said_to_wait(ctest_t *test) {
    two_answers_correction_left(test, TWO_ANSWERS_NO_KEY);
}

static void t_a_lost_correction_is_not_said_to_wait_in_every_setting(ctest_t *test) {
    for (uint8_t variant = TWO_ANSWERS_BASE; variant < TWO_ANSWERS_VARIANTS; variant++) {
        two_answers_lost_correction(test, variant);
    }
}

static void t_a_handed_stale_correction_says_what_to_do(ctest_t *test) {
    two_answers_handed_stale(test, TWO_ANSWERS_BASE);
}

static void t_a_handed_stale_correction_with_publishing_off_says_what_to_do(ctest_t *test) {
    two_answers_handed_stale(test, TWO_ANSWERS_OFF);
}

static void t_a_handed_stale_correction_on_a_disabled_channel_says_what_to_do(ctest_t *test) {
    two_answers_handed_stale(test, TWO_ANSWERS_DISABLED);
}

static void t_a_handed_stale_correction_during_a_pause_says_what_to_do(ctest_t *test) {
    two_answers_handed_stale(test, TWO_ANSWERS_PAUSE);
}

static void t_a_handed_stale_correction_without_a_key_says_what_to_do(ctest_t *test) {
    two_answers_handed_stale(test, TWO_ANSWERS_NO_KEY);
}

static void t_a_correction_to_make_by_hand_keeps_its_row(ctest_t *test) {
    static const char *const STORIES[] = {"leasd", "leasV"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        two_answers_capture_all(test);
        CHECK(test, two_answers_says(two_answers_waiting, "waiting: 1\n"));
        CHECK(test, two_answers_says(two_answers_waiting, "has to be made by hand in the channel"));
        CHECK(test, two_answers_says(two_answers_alerts, "has to be made by hand in the channel"));
    }
}

static void t_a_correction_that_never_left_a_withdrawn_post_is_not_due(ctest_t *test) {
    CHECK(test, walk_play(test, "leask"));
    two_answers_capture_all(test);
    CHECK(test, two_answers_says(two_answers_where, "state=never sent, the post was withdrawn or changed"));
    CHECK(test, !two_answers_says(two_answers_where, "state=due"));
}

static void t_no_row_names_the_switch_for_a_text_that_goes_no_more(ctest_t *test) {
    static const char *const STORIES[] = {"hsm", "hsd"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        two_answers_capture_all(test);
        CHECK(test, two_answers_says(two_answers_waiting, "action=show"));
        CHECK(test, two_answers_says(two_answers_waiting, "leave the channel as it is: this text does not go out any more"));
        CHECK(test, !two_answers_says(two_answers_waiting, "switch_set"));
        CHECK(test, two_answers_says(two_answers_show, "To post it after all, call withdraw"));
    }
}

static void t_a_held_correction_is_promised_only_when_it_would_go(ctest_t *test) {
    static const char *const STORIES[] = {"leasm", "leasO"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        two_answers_capture_all(test);
        two_answers_check_no_promise(test);
    }
    CHECK(test, walk_play(test, "leasq"));
    two_answers_capture_all(test);
    CHECK(test, two_answers_says(two_answers_show, "nothing changes online: the club's rules do not allow a word"));
    CHECK(test, !two_answers_says(two_answers_show, "by itself"));
    CHECK(test, walk_play(test, "leas"));
    two_answers_capture_all(test);
    CHECK(test, two_answers_says(two_answers_show, "the change goes out by itself at once"));
}

CTEST_SUITE("posting_two_answers",
            {"no_row_names_the_switch_for_a_text_that_goes_no_more",
             t_no_row_names_the_switch_for_a_text_that_goes_no_more},
            {"a_held_correction_is_promised_only_when_it_would_go",
             t_a_held_correction_is_promised_only_when_it_would_go},
            {"a_correction_to_make_by_hand_keeps_its_row", t_a_correction_to_make_by_hand_keeps_its_row},
            {"a_correction_that_never_left_a_withdrawn_post_is_not_due",
             t_a_correction_that_never_left_a_withdrawn_post_is_not_due},
            {"a_correction_that_left_is_not_said_to_wait", t_a_correction_that_left_is_not_said_to_wait},
            {"a_correction_that_left_with_publishing_off_is_not_said_to_wait",
             t_a_correction_that_left_with_publishing_off_is_not_said_to_wait},
            {"a_correction_that_left_on_a_disabled_channel_is_not_said_to_wait",
             t_a_correction_that_left_on_a_disabled_channel_is_not_said_to_wait},
            {"a_correction_that_left_during_a_pause_is_not_said_to_wait",
             t_a_correction_that_left_during_a_pause_is_not_said_to_wait},
            {"a_correction_that_left_without_a_key_is_not_said_to_wait",
             t_a_correction_that_left_without_a_key_is_not_said_to_wait},
            {"a_lost_correction_is_not_said_to_wait_in_every_setting",
             t_a_lost_correction_is_not_said_to_wait_in_every_setting},
            {"a_handed_stale_correction_says_what_to_do", t_a_handed_stale_correction_says_what_to_do},
            {"a_handed_stale_correction_with_publishing_off_says_what_to_do",
             t_a_handed_stale_correction_with_publishing_off_says_what_to_do},
            {"a_handed_stale_correction_on_a_disabled_channel_says_what_to_do",
             t_a_handed_stale_correction_on_a_disabled_channel_says_what_to_do},
            {"a_handed_stale_correction_during_a_pause_says_what_to_do",
             t_a_handed_stale_correction_during_a_pause_says_what_to_do},
            {"a_handed_stale_correction_without_a_key_says_what_to_do",
             t_a_handed_stale_correction_without_a_key_says_what_to_do})
