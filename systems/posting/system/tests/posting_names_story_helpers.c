#include "systems/posting/system/tests/posting_names_story_helpers.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

static const char *const POSTING_NAMES_STORY_NIGHTS[POSTING_NAMES_STORY_EVENT_COUNT] = {
    "Night One", "Night Two", "Night Three", "Night Four", "Night Five",
    "Night Six", "Night Seven", "Night Eight", "Night Nine"
};
char posting_names_story_eight_list[POSTING_NAMES_STORY_EVENT_LIST];
char posting_names_story_nine_list[POSTING_NAMES_STORY_EVENT_LIST];
char posting_names_story_two_list[POSTING_NAMES_STORY_EVENT_LIST];

uint32_t posting_names_story_count(const char *text, const char *needle) {
    const size_t step = strlen(needle);
    const char *cursor = strstr(text, needle);
    uint32_t count = 0;
    while (cursor != NULL) {
        count += 1u;
        cursor = strstr(cursor + step, needle);
    }
    return count;
}

void posting_names_story_no_name(ctest_t *test, const char *name) {
    static char where_args[96];
    (void)snprintf(where_args, sizeof where_args, "{\"event_id\":\"%s\"}", posting_names_night);
    posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    posting_kit_true(test, strstr(approval_kit_reply(), name) == NULL, __LINE__);
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    posting_kit_true(test, strstr(approval_kit_reply(), name) == NULL, __LINE__);
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"), __LINE__);
    posting_kit_true(test, strstr(approval_kit_reply(), name) == NULL, __LINE__);
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"), __LINE__);
    posting_kit_true(test, strstr(approval_kit_reply(), name) == NULL, __LINE__);
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WHERE, where_args) || strlen(approval_kit_reply()) > 0u, __LINE__);
    posting_kit_true(test, strstr(approval_kit_reply(), name) == NULL, __LINE__);
}

void posting_names_story_no_hidden(ctest_t *test) {
    posting_names_story_no_name(test, POSTING_NAMES_WITNESS_NAME);
}

void posting_names_story_open(ctest_t *test) {
    posting_names_kit_open(test);
    posting_names_kit_witness(test);
}

void posting_names_story_start_named(ctest_t *test) {
    posting_names_story_open(test);
    posting_kit_true(test, posting_names_kit_compose(test, posting_names_kit_events()), __LINE__);
    posting_names_kit_note_post(test);
}

void posting_names_story_change(ctest_t *test, uint32_t variant) {
    if (variant == POSTING_NAMES_STORY_MOVED) {
        approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    } else if (variant == POSTING_NAMES_STORY_ENDS_LATER) {
        approval_kit_event_until(test, POSTING_NAMES_FAR, POSTING_NAMES_FAR + 10800, POSTING_NAMES_PUBLISHED);
    } else if (variant == POSTING_NAMES_STORY_RENAMED) {
        approval_kit_name(test, "Lantern Supper");
    } else if (variant == POSTING_NAMES_STORY_CANCELLED) {
        approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_CANCELLED);
    } else if (variant == POSTING_NAMES_STORY_HIDDEN) {
        approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    } else {
        approval_kit_remove_event(test);
    }
}

bool posting_names_story_change_is_named(uint32_t variant) {
    if (variant == POSTING_NAMES_STORY_MOVED) {
        return approval_kit_says("Winter Show: was Sunday, 14 February 2027 at 12:00, now Sunday, 14 February 2027 at 13:00");
    }
    if (variant == POSTING_NAMES_STORY_ENDS_LATER) {
        return approval_kit_says("Winter Show: ended Sunday, 14 February 2027 at 14:00, now ends Sunday, 14 February 2027 at 15:00");
    }
    if (variant == POSTING_NAMES_STORY_RENAMED) {
        return approval_kit_says("Winter Show: now called Lantern Supper");
    }
    if (variant == POSTING_NAMES_STORY_CANCELLED) {
        return approval_kit_says("Winter Show: was Sunday, 14 February 2027 at 12:00, now cancelled");
    }
    if (variant == POSTING_NAMES_STORY_HIDDEN) {
        return approval_kit_says("an event on Sunday, 14 February 2027 at 12:00 is no longer public") &&
               !approval_kit_says("Winter Show");
    }
    return approval_kit_says("Winter Show: was Sunday, 14 February 2027 at 12:00, now removed");
}

bool posting_names_story_change_takes_it_out(uint32_t variant) {
    return variant == POSTING_NAMES_STORY_HIDDEN || variant == POSTING_NAMES_STORY_REMOVED;
}

void posting_names_story_finish_change(ctest_t *test, uint32_t variant) {
    if (posting_names_story_change_takes_it_out(variant)) {
        posting_kit_true(test, approval_kit_says("action=show post_id="), __LINE__);
        posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
        posting_kit_true(test, approval_kit_says("call edit with the whole text in `text` and in `events` the list without it"), __LINE__);
        posting_kit_true(test, !posting_names_kit_approve(test), __LINE__);
        posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"), __LINE__);
    } else {
        posting_kit_true(test, approval_kit_says("action=approve post_id="), __LINE__);
        posting_kit_true(test, approval_kit_says("do=look at it with show, then approve it and schedule it again; or withdraw it"), __LINE__);
    }
    posting_names_kit_send(test);
    posting_kit_u64(test, approval_kit_calls(), 1, __LINE__);
    if (variant == POSTING_NAMES_STORY_HIDDEN) {
        posting_names_story_no_name(test, "Winter Show");
    }
}

void posting_names_story_change_case(ctest_t *test, uint32_t variant) {
    posting_names_story_start_named(test);
    posting_names_kit_plan(test);
    posting_names_story_change(test, variant);
    approval_kit_run_to_call(test);
    posting_kit_u64(test, approval_kit_calls(), 0, __LINE__);
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    posting_kit_true(test, approval_kit_says("alert kind=approval_lost"), __LINE__);
    posting_kit_u64(test, posting_names_story_count(approval_kit_reply(), "alert kind="), 1, __LINE__);
    posting_kit_true(test, strstr(approval_kit_reply(), posting_names_post) != NULL, __LINE__);
    posting_kit_true(test, posting_names_story_change_is_named(variant), __LINE__);
    posting_names_story_finish_change(test, variant);
    posting_names_story_no_hidden(test);
}

void posting_names_story_nine_lists(ctest_t *test) {
    static char hexes[POSTING_NAMES_STORY_EVENT_COUNT][2 * EDITORIAL_ID_BYTES + 1];
    static const char *ids[POSTING_NAMES_STORY_EVENT_COUNT];
    posting_names_story_open(test);
    for (uint32_t index = 0; index < POSTING_NAMES_STORY_EVENT_COUNT; index++) {
        const uint32_t event_num = APPROVAL_KIT_EVENT + index;
        approval_kit_event_until_of(test, event_num, POSTING_NAMES_FAR + (int64_t)index * POSTING_NAMES_DAY,
                                    POSTING_NAMES_PUBLISHED);
        approval_kit_name_of(test, event_num, POSTING_NAMES_STORY_NIGHTS[index]);
        posting_names_kit_event_hex(event_num, hexes[index]);
        ids[index] = hexes[index];
    }
    posting_names_kit_events_from(posting_names_story_eight_list, sizeof posting_names_story_eight_list, ids,
                                  POSTING_NAMES_STORY_EIGHT);
    posting_names_kit_events_from(posting_names_story_nine_list, sizeof posting_names_story_nine_list, ids,
                                  POSTING_NAMES_STORY_EVENT_COUNT);
}

void posting_names_story_two_lists(ctest_t *test) {
    static char second[2 * EDITORIAL_ID_BYTES + 1];
    static const char *ids[2];
    posting_names_story_open(test);
    approval_kit_event_until_of(test, POSTING_NAMES_STORY_SECOND,
                                POSTING_NAMES_FAR + POSTING_NAMES_STORY_SECOND_DAY * POSTING_NAMES_DAY,
                                POSTING_NAMES_PUBLISHED);
    approval_kit_name_of(test, POSTING_NAMES_STORY_SECOND, "Late Show");
    posting_names_kit_event_hex(POSTING_NAMES_STORY_SECOND, second);
    ids[0] = posting_names_night;
    ids[1] = second;
    posting_names_kit_events_from(posting_names_story_two_list, sizeof posting_names_story_two_list, ids, 2u);
}

void posting_names_story_plan_restarted(ctest_t *test) {
    posting_kit_true(test, posting_names_kit_approve(test), __LINE__);
    approval_kit_restart(test);
    posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""), __LINE__);
    approval_kit_restart(test);
}

void posting_names_story_send_restarted(ctest_t *test) {
    posting_names_story_plan_restarted(test);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, POSTING_NAMES_SENT);
    approval_kit_restart(test);
    posting_kit_u64(test, approval_kit_calls(), 1, __LINE__);
    posting_kit_u64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1, __LINE__);
}

void posting_names_story_begin_named_again(ctest_t *test) {
    posting_names_kit_open(test);
    approval_kit_restart(test);
    posting_names_kit_witness(test);
    approval_kit_restart(test);
    posting_kit_true(test, posting_names_kit_compose(test, posting_names_kit_events()), __LINE__);
    approval_kit_restart(test);
    posting_names_kit_note_post(test);
}

void posting_names_story_moved_restarted(ctest_t *test) {
    posting_names_story_begin_named_again(test);
    posting_names_story_plan_restarted(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    posting_kit_u64(test, approval_kit_calls(), 0, __LINE__);
    posting_kit_true(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"), __LINE__);
    posting_kit_true(test, approval_kit_says("Winter Show: was Sunday, 14 February 2027 at 12:00, now Sunday, 14 February 2027 at 13:00"), __LINE__);
    approval_kit_restart(test);
    posting_names_story_send_restarted(test);
    posting_names_story_no_hidden(test);
}

void posting_names_story_second_event_restarted(ctest_t *test) {
    approval_kit_event_until_of(test, POSTING_NAMES_STORY_SECOND,
                                POSTING_NAMES_FAR + POSTING_NAMES_STORY_SECOND_DAY * POSTING_NAMES_DAY,
                                POSTING_NAMES_PUBLISHED);
    approval_kit_restart(test);
    approval_kit_name_of(test, POSTING_NAMES_STORY_SECOND, "Late Show");
    approval_kit_restart(test);
}

void posting_names_story_compose_two_restarted(ctest_t *test) {
    static char second[2 * EDITORIAL_ID_BYTES + 1];
    static const char *ids[2];
    posting_names_kit_event_hex(POSTING_NAMES_STORY_SECOND, second);
    ids[0] = posting_names_night;
    ids[1] = second;
    posting_names_kit_events_from(posting_names_story_two_list, sizeof posting_names_story_two_list, ids, 2u);
    posting_kit_true(test, posting_names_kit_compose(test, posting_names_story_two_list), __LINE__);
    approval_kit_restart(test);
    posting_names_kit_note_post(test);
}

void posting_names_story_second_move_restarted(ctest_t *test) {
    posting_kit_i64(test, posting_bench_tick(approval_kit_bench(), POSTING_NAMES_STORY_SEEK_S), EVSTEP_DONE, __LINE__);
    approval_kit_restart(test);
    approval_kit_event_until_of(test, POSTING_NAMES_STORY_SECOND,
                                POSTING_NAMES_FAR + POSTING_NAMES_STORY_SECOND_DAY * POSTING_NAMES_DAY + 3600,
                                POSTING_NAMES_PUBLISHED);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    posting_kit_u64(test, approval_kit_calls(), 0, __LINE__);
    posting_kit_true(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"), __LINE__);
    posting_kit_true(test, approval_kit_says("Late Show: was Wednesday, 17 February 2027 at 12:00, now Wednesday, 17 February 2027 at 13:00"), __LINE__);
    approval_kit_restart(test);
}

void posting_names_story_second_restarted(ctest_t *test) {
    posting_names_kit_open(test);
    approval_kit_restart(test);
    posting_names_kit_witness(test);
    approval_kit_restart(test);
    posting_names_story_second_event_restarted(test);
    posting_names_story_compose_two_restarted(test);
    posting_names_story_plan_restarted(test);
    posting_names_story_second_move_restarted(test);
    posting_names_story_send_restarted(test);
    posting_names_story_no_hidden(test);
}

void posting_names_story_manual_setup(ctest_t *test) {
    const e2e_chan_spec spec = {
        .channel = 1u, .mode = EDITORIAL_MODE_MANUAL, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
        .service = 0u, .flags = POSTING_NAMES_FLAGS, .image_max = 4u, .name = "chan"
    };
    posting_names_story_start_named(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    posting_kit_i64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE, __LINE__);
}

void posting_names_story_desk_setup(ctest_t *test) {
    const e2e_chan_spec spec = {
        .channel = 1u, .mode = EDITORIAL_MODE_DESK, .outcome_class = EDITORIAL_CLASS_DESK,
        .service = 0u, .flags = POSTING_NAMES_FLAGS, .image_max = 4u, .name = "chan"
    };
    const assist_playbook_set playbook = {.playbook_hash = {0x5Au}, .channel = 1u, .name_bytes = 8u};
    unsigned char room[sizeof playbook + 8u];
    posting_names_story_start_named(test);
    posting_kit_i64(test, e2e_set_channel(approval_kit_bench(), &spec), EVSTEP_DONE, __LINE__);
    memcpy(room, &playbook, sizeof playbook);
    memcpy(room + sizeof playbook, "desk_pub", 8u);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), ASSIST_PLAYBOOK_SET, room,
                                          posting_kit_u32(sizeof playbook + 8u)), EVSTEP_DONE, __LINE__);
}

void posting_names_story_list_edit_renews_mark(ctest_t *test) {
    posting_names_story_start_named(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"), __LINE__);
    posting_kit_true(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    posting_kit_true(test, !approval_kit_says("Changed since this text was written or approved"), __LINE__);
}
