#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static const char HELD_BOTH_DOORS[] = "action=channel_set channel=1 do=switch the channel on in its settings with channel_set and "
                                      "switch publishing on with switch_set";

static void held_key(ctest_t *test, uint32_t change, bool there) {
    channels_key_changed event = {.at_utc = POSTING_BENCH_START_UTC + (int64_t)change, .change = change,
                                  .key = POSTING_KEYS_TELEGRAM_BOT_LIVE, .person = 1u,
                                  .action = there ? CHANNELS_KEY_SET : CHANNELS_KEY_REMOVED, .is_set = there ? 1u : 0u};
    if (there) event.fingerprint[0] = 0x42u;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_KEY_CHANGED, &event, sizeof event), EVSTEP_DONE);
}

static bool held_says(ctest_t *test, uint16_t tool, const char *words) {
    if (tool == POSTING_TOOL_SHOW) (void)walk_post_tool(test, tool, "");
    else (void)approval_kit_tool(test, tool, "{}");
    return strstr(approval_kit_reply(), words) != NULL;
}

static void held_paused_without_a_key(ctest_t *test) {
    CHECK(test, walk_play(test, "nss"));
    held_key(test, 1u, true);
    held_key(test, 2u, false);
    CHECK(test, walk_act(test, '^'));
}

static void t_a_missing_key_is_named_before_a_pause(ctest_t *test) {
    held_paused_without_a_key(test);
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "alert kind=posts_held "));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "do=put the key for this channel in place on the server"));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "state=waits, the key of the channel's bot is missing action=show channel=1 "
                                                      "do=put the key for this channel in place on the server: then it goes out by itself"));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "by itself after the pause"));
    CHECK(test, held_says(test, POSTING_TOOL_SHOW, "state: waits, the key of the channel's bot is missing"));
    const uint32_t calls = approval_kit_calls();
    held_key(test, 3u, true);
    walk_run();
    walk_pass(1000u);
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

static void t_the_switch_is_named_before_a_pause(ctest_t *test) {
    CHECK(test, walk_play(test, "nss^s"));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "state=waits, the channel is switched off action=switch_set"));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "by itself after the pause"));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "because the channel is switched off action=switch_set"));
    const uint32_t calls = approval_kit_calls();
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_a_post_is_held_once_by_its_newest_version(ctest_t *test) {
    CHECK(test, walk_play(test, "leaeseae"));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "alert kind=posts_held "));
    CHECK(test, walk_act(test, 'a'));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, " severity=info count=1 reason="));
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 's'));
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

static void held_correction_by_hand(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "reason=1 approved correction has to be made by hand in the channel action=waiting"));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "action=switch_set"));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "this approved correction has to be made by hand in the channel"));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "action=switch_set"));
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 's'));
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "alert kind=posts_held "));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "action=reject post_id="));
}

static void t_a_correction_for_a_person_is_named_while_switched_off(ctest_t *test) {
    held_correction_by_hand(test, "leaCs");
}

static void t_a_correction_after_a_moved_destination_is_named_too(ctest_t *test) {
    held_correction_by_hand(test, "leaVs");
}

static void t_no_text_that_must_stay_away_is_put_there_by_hand(ctest_t *test) {
    static const char *const STORIES[] = {"leaCsw", "leaCsq", "leaCsk", "leaCsz", "leaVsw", "leaVsq", "leJaCsF"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "made by hand"));
        CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "made by hand"));
        CHECK(test, walk_is_clean(test, STORIES[index]));
    }
}

static void held_enabled(ctest_t *test, uint8_t enabled) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set item = {.channel = walk_now()->channel, .mode = EDITORIAL_MODE_API, .enabled = enabled, .lang_count = 1u,
                                        .name_bytes = 4u};
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
    walk_now()->is_off = enabled == 0u ? 1u : 0u;
    if (enabled != 0u) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, 1u), EVSTEP_DONE);
}

static void held_deletion_row(ctest_t *test, uint16_t tool, const char *step) {
    CHECK(test, held_says(test, tool, step));
    CHECK(test, held_says(test, tool, ": then Simple deletes it by itself"));
    CHECK(test, !held_says(test, tool, "by hand"));
}

static void held_deletion_leaves(ctest_t *test, uint32_t calls) {
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

static void held_deletion_while_off(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    held_deletion_row(test, POSTING_TOOL_ALERTS, "action=switch_set channel=1 do=switch publishing on with switch_set");
    held_deletion_row(test, POSTING_TOOL_WAITING, "action=switch_set channel=1 do=switch publishing on with switch_set");
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 's'));
    held_deletion_leaves(test, calls);
}

static void t_a_deletion_behind_the_switch_goes_by_itself(ctest_t *test) {
    held_deletion_while_off(test, "lsz");
}

static void t_a_refused_deletion_is_asked_again_by_itself(ctest_t *test) {
    held_deletion_while_off(test, "lwfsw");
}

static void t_a_deletion_behind_a_disabled_channel(ctest_t *test) {
    CHECK(test, walk_play(test, "l"));
    held_enabled(test, 0u);
    CHECK(test, walk_act(test, 'z'));
    held_deletion_row(test, POSTING_TOOL_ALERTS, HELD_BOTH_DOORS);
    held_deletion_row(test, POSTING_TOOL_WAITING, HELD_BOTH_DOORS);
    const uint32_t calls = approval_kit_calls();
    held_enabled(test, 1u);
    held_deletion_leaves(test, calls);
}

static void t_a_deletion_without_a_key_is_named(ctest_t *test) {
    static const char *const STEP = "action=show channel=1 do=put the key for this channel in place on the server";
    CHECK(test, walk_play(test, "l"));
    held_key(test, 1u, true);
    held_key(test, 2u, false);
    CHECK(test, walk_act(test, 'z'));
    held_deletion_row(test, POSTING_TOOL_ALERTS, STEP);
    held_deletion_row(test, POSTING_TOOL_WAITING, STEP);
    const uint32_t calls = approval_kit_calls();
    held_key(test, 3u, true);
    held_deletion_leaves(test, calls);
}

static void t_a_deletion_without_a_key_behind_a_disabled_channel(ctest_t *test) {
    CHECK(test, walk_play(test, "l"));
    held_key(test, 1u, true);
    held_key(test, 2u, false);
    held_enabled(test, 0u);
    CHECK(test, walk_act(test, 'z'));
    static const char *const BOTH = "action=channel_set channel=1 do=switch the channel on in its settings with channel_set and "
                                    "put the key for this channel in place on the server and switch publishing on with switch_set";
    held_deletion_row(test, POSTING_TOOL_ALERTS, BOTH);
    held_deletion_row(test, POSTING_TOOL_WAITING, BOTH);
    held_enabled(test, 1u);
    held_deletion_row(test, POSTING_TOOL_ALERTS, "do=put the key for this channel in place on the server");
    const uint32_t calls = approval_kit_calls();
    held_key(test, 3u, true);
    held_deletion_leaves(test, calls);
}

static void t_a_lost_deletion_is_not_said_to_wait(ctest_t *test) {
    CHECK(test, walk_play(test, "lwxs"));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "alert kind=unknown_gave_up "));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "its deletion waits"));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "its deletion waits"));
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 's'));
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void held_quiet_plan(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "reason=nothing goes out: its day became a quiet day"));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "do=withdraw it, or schedule it for a day that is not quiet; at the end "
                                                      "switch publishing on with switch_set"));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "it goes out by itself"));
    CHECK(test, held_says(test, POSTING_TOOL_SHOW, "as things stand: nothing goes out: its day became a quiet day"));
}

static void t_a_quiet_plan_is_not_promised_behind_the_switch(ctest_t *test) {
    held_quiet_plan(test, "Qps~");
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 's'));
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_a_quiet_plan_on_a_disabled_channel(ctest_t *test) {
    CHECK(test, walk_play(test, "Qp~"));
    held_enabled(test, 0u);
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "reason=nothing goes out: its day became a quiet day"));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "it goes out by itself"));
    const uint32_t calls = approval_kit_calls();
    held_enabled(test, 1u);
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void held_due_on_a_new_quiet_day(ctest_t *test, bool is_switched) {
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "does not go out, also when the channel runs again: today became a quiet day action=waiting"));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "by itself"));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "do=today became a quiet day, so it does not go out unless that is taken back: withdraw it"));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "by itself"));
    const uint32_t calls = approval_kit_calls();
    if (is_switched) CHECK(test, walk_act(test, 's'));
    else held_enabled(test, 1u);
    walk_run();
    walk_pass(1000u);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "not sent: its day was made a quiet day while it waited to leave"));
}

static void t_a_due_post_behind_the_switch_on_a_new_quiet_day(ctest_t *test) {
    CHECK(test, walk_play(test, "ns~"));
    held_due_on_a_new_quiet_day(test, true);
}

static void t_the_way_to_another_day_can_be_walked_while_held(ctest_t *test) {
    CHECK(test, walk_play(test, "ns~"));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "withdraw it; to post it on another day, then call edit, approve and schedule"));
    const uint32_t calls = approval_kit_calls();
    CHECK(test, walk_act(test, 'w') && walk_act(test, 'e') && walk_act(test, 'a') && walk_act(test, '+'));
    CHECK(test, walk_act(test, 's'));
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    walk_pass((uint32_t)WALK_DAY_S + 60u);
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), calls + 1u);
}

static void t_a_due_post_on_a_disabled_channel_on_a_new_quiet_day(ctest_t *test) {
    CHECK(test, walk_play(test, "ns"));
    held_enabled(test, 0u);
    CHECK(test, walk_act(test, 's') && walk_act(test, '~'));
    held_due_on_a_new_quiet_day(test, false);
}

static void held_small_caption(ctest_t *test) {
    static const char plain[] = "chan";
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_desc) + sizeof plain - 1u];
    const editorial_channel_desc desc = {
        .text_max_chars = 2200u, .caption_max_chars = 5u, .image_max_bytes = 5242880u, .sched_max_s = 86400u,
        .flags = walk_now()->flags, .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 4u, .channel = walk_now()->channel,
        .mode = EDITORIAL_MODE_API, .outcome_class = 2u, .service = walk_now()->channel, .enabled = 1u,
        .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u, .langs = {'e', 'n'}, .name_bytes = 4u};
    memcpy(room, &desc, sizeof desc);
    memcpy(room + sizeof desc, plain, sizeof plain - 1u);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_DESC, room, sizeof room), EVSTEP_DONE);
}

static void held_long_row(ctest_t *test) {
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "reason=its text is longer than the channel takes: "));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, " characters, the channel takes "));
    CHECK(test, held_says(test, POSTING_TOOL_WAITING, "action=withdraw post_id="));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "action=switch_set"));
}

static void held_nothing_leaves(ctest_t *test) {
    const uint32_t calls = approval_kit_calls();
    walk_run();
    walk_pass(1000u);
    walk_run();
    walk_pass(4000u);
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_a_long_text_behind_the_switch_asks_for_an_edit(ctest_t *test) {
    CHECK(test, walk_play(test, "ns<"));
    held_long_row(test);
    CHECK(test, walk_act(test, 's'));
    held_nothing_leaves(test);
    held_long_row(test);
}

static void t_a_picture_after_the_yes_is_named_until_its_time(ctest_t *test) {
    CHECK(test, walk_play(test, "Zs"));
    held_small_caption(test);
    CHECK_EQ_I64(test, e2e_seed_event_image(approval_kit_bench(), APPROVAL_KIT_EVENT, "poster", "https://media.example.test/poster.jpg"),
                 EVSTEP_DONE);
    walk_pass(1u);
    held_long_row(test);
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "nothing goes out: the text is longer than this channel takes now"));
    CHECK(test, !held_says(test, POSTING_TOOL_ALERTS, "it goes out by itself"));
    CHECK(test, walk_act(test, 's'));
    held_long_row(test);
    held_nothing_leaves(test);
}

static void t_a_long_text_on_a_running_channel_asks_the_same(ctest_t *test) {
    CHECK(test, walk_play(test, "n<"));
    held_nothing_leaves(test);
    held_long_row(test);
}

static void held_show_gives_the_reason_of_approve(ctest_t *test, const char *story, const char *reason) {
    char words[160];
    (void)snprintf(words, sizeof words, "A new text does not go out: %s", reason);
    CHECK(test, walk_play(test, story));
    CHECK(test, held_says(test, POSTING_TOOL_SHOW, words));
    (void)snprintf(words, sizeof words, "nothing, `approve` refuses this post now: %s", reason);
    CHECK(test, held_says(test, POSTING_TOOL_SHOW, words));
}

static void t_show_names_the_word_not_the_event(ctest_t *test) {
    held_show_gives_the_reason_of_approve(test, "lDkeq", "post text contains a restricted term");
    held_show_gives_the_reason_of_approve(test, "lDzeq", "post text contains a restricted term");
}

static void t_show_names_the_length_not_the_event(ctest_t *test) {
    held_show_gives_the_reason_of_approve(test, "lDke<", "its text is longer than the channel takes");
}

static void held_names_the_switch_only_in_alerts(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    CHECK(test, held_says(test, POSTING_TOOL_ALERTS, "; at the end switch publishing on with switch_set, "));
    CHECK(test, !held_says(test, POSTING_TOOL_WAITING, "at the end "));
    CHECK(test, !held_says(test, POSTING_TOOL_SHOW, "at the end "));
}

static void t_only_the_alerts_name_the_switch_first(ctest_t *test) {
    held_names_the_switch_only_in_alerts(test, "Qps~");
    held_names_the_switch_only_in_alerts(test, "lms");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WHERE, "{\"event_id\":\"20000000000000000000000000000029\"}"));
    CHECK(test, strstr(approval_kit_reply(), "at the end ") == NULL);
}

CTEST_SUITE("posting_held_whole", {"a_missing_key_is_named_before_a_pause", t_a_missing_key_is_named_before_a_pause},
            {"only_the_alerts_name_the_switch_first", t_only_the_alerts_name_the_switch_first},
            {"the_switch_is_named_before_a_pause", t_the_switch_is_named_before_a_pause},
            {"a_post_is_held_once_by_its_newest_version", t_a_post_is_held_once_by_its_newest_version},
            {"a_correction_for_a_person_is_named_while_switched_off", t_a_correction_for_a_person_is_named_while_switched_off},
            {"a_correction_after_a_moved_destination_is_named_too", t_a_correction_after_a_moved_destination_is_named_too},
            {"no_text_that_must_stay_away_is_put_there_by_hand", t_no_text_that_must_stay_away_is_put_there_by_hand},
            {"a_deletion_behind_the_switch_goes_by_itself", t_a_deletion_behind_the_switch_goes_by_itself},
            {"a_refused_deletion_is_asked_again_by_itself", t_a_refused_deletion_is_asked_again_by_itself},
            {"a_deletion_behind_a_disabled_channel", t_a_deletion_behind_a_disabled_channel},
            {"a_deletion_without_a_key_is_named", t_a_deletion_without_a_key_is_named},
            {"a_deletion_without_a_key_behind_a_disabled_channel", t_a_deletion_without_a_key_behind_a_disabled_channel},
            {"a_lost_deletion_is_not_said_to_wait", t_a_lost_deletion_is_not_said_to_wait},
            {"a_quiet_plan_is_not_promised_behind_the_switch", t_a_quiet_plan_is_not_promised_behind_the_switch},
            {"a_quiet_plan_on_a_disabled_channel", t_a_quiet_plan_on_a_disabled_channel},
            {"a_due_post_behind_the_switch_on_a_new_quiet_day", t_a_due_post_behind_the_switch_on_a_new_quiet_day},
            {"the_way_to_another_day_can_be_walked_while_held", t_the_way_to_another_day_can_be_walked_while_held},
            {"a_due_post_on_a_disabled_channel_on_a_new_quiet_day", t_a_due_post_on_a_disabled_channel_on_a_new_quiet_day},
            {"a_long_text_behind_the_switch_asks_for_an_edit", t_a_long_text_behind_the_switch_asks_for_an_edit},
            {"a_picture_after_the_yes_is_named_until_its_time", t_a_picture_after_the_yes_is_named_until_its_time},
            {"a_long_text_on_a_running_channel_asks_the_same", t_a_long_text_on_a_running_channel_asks_the_same},
            {"show_names_the_word_not_the_event", t_show_names_the_word_not_the_event},
            {"show_names_the_length_not_the_event", t_show_names_the_length_not_the_event})
