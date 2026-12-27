#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { YES_CHANNEL = 1, YES_SOON = POSTING_BENCH_START_UTC + 50, YES_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE,
       YES_PUBLIC = 1, YES_OVER = 2, YES_CANCELLED = 3, YES_HIDDEN = 4, YES_HOUR_S = 3600 };

typedef struct yes_case {
    const char *online;
    const char *then;
    const char *after;
    uint32_t calls;
    uint32_t reserved;
} yes_case;

static const char YES_ONLINE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char YES_CHANGES[] = "\nonline: this post is live. After the approval the message online changes to the text below; until the change has gone out,"
                                  " it stays as it is. If the text online is right, do not approve this one.";
static const char YES_LEFT[] = "\nonline: this post is live and stays online as it is, also after the approval. Nothing has to be done unless the"
                               " text online is wrong. To correct it, approve this new text, then ";
static const char YES_WITHDRAWN[] = "\nonline: this post was withdrawn and its message is still online. To end it, delete it there by hand, then call resolve"
                                    " as `alerts` says.";
static const char YES_ENDED[] = "\nonline: the event was cancelled, and the message of this post is still online. To end it, delete it there by hand, then call"
                                " resolve as `alerts` says.";
static const char YES_GONE[] = "\nonline: the event was removed, and the message of this post is still online. To end it, delete it there by hand, then call"
                               " resolve as `alerts` says.";
static const char YES_WANTED[] = " Or approve this new text: then the post is wanted again and the text changes the live message.\n";
static const char YES_AT_ONCE[] = "\nafter approve: the change goes out by itself at once\n";
static const char YES_NOTHING[] = "\nafter approve: Simple changes nothing online, a person has to change the post there: ";

static void yes_live(ctest_t *test, uint16_t flags) {
    approval_kit_open(test, YES_CHANNEL, flags);
    approval_kit_schedule(test, YES_CHANNEL, YES_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, YES_ONLINE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void yes_edit(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Doors open at ten.\""));
}

static void yes_correct(ctest_t *test) {
    yes_live(test, YES_CAN_BOTH);
    yes_edit(test);
}

static void yes_switch(ctest_t *test, uint8_t is_on) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), YES_CHANNEL, is_on), EVSTEP_DONE);
}

static void yes_says(ctest_t *test, const char *words) {
    CHECK_EQ_STR(test, approval_kit_says(words) ? words : approval_kit_reply(), words);
}

static uint32_t yes_calls_after(ctest_t *test) {
    const uint32_t before = approval_kit_calls();
    CHECK(test, approval_kit_approve(test));
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    return approval_kit_calls() - before;
}

static void yes_judge(ctest_t *test, const yes_case *item) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    yes_says(test, item->online);
    yes_says(test, item->then);
    yes_says(test, item->after);
    CHECK(test, (item->online == YES_CHANGES) != approval_kit_says("stays online as it is"));
    CHECK_EQ_U64(test, yes_calls_after(test), item->calls);
    if (item->calls != 0u) CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void t_a_new_post_has_no_row(ctest_t *test) {
    approval_kit_open(test, YES_CHANNEL, YES_CAN_BOTH);
    approval_kit_draft(test, YES_CHANNEL);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("\nonline: "));
    yes_says(test, "\nafter approve: it still has to be scheduled\n");
    CHECK_EQ_U64(test, yes_calls_after(test), 0);
}

static void t_a_correction_changes_the_message(ctest_t *test) {
    yes_correct(test);
    yes_judge(test, &(yes_case){YES_CHANGES, "do not approve this one.\n", YES_AT_ONCE, 1u, 0u});
}

static void t_a_correction_waits_for_the_switch(ctest_t *test) {
    yes_correct(test);
    yes_switch(test, 0);
    yes_judge(test, &(yes_case){YES_CHANGES, "do not approve this one.\n",
                                "\nafter approve: nothing goes out while publishing is switched off; when it is switched on in time, the change"
                                " goes out by itself", 0u, 0u});
    yes_switch(test, 1);
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    CHECK(test, approval_kit_calls() == 2u && e2e_area_has_request_text(approval_kit_bench(), "/editMessage"));
}

static void t_a_correction_after_the_event_moved(ctest_t *test) {
    yes_correct(test);
    approval_kit_event(test, APPROVAL_KIT_START + YES_HOUR_S, YES_PUBLIC);
    yes_judge(test, &(yes_case){YES_CHANGES, " do not approve this one. Changed since then: the event was moved from Friday, 15 January 2027 at 12:00 to"
                                             " Friday, 15 January 2027 at 13:00 after this post was written. If the text online names the"
                                             " old time, it is wrong now.\n",
                                YES_AT_ONCE, 1u, 0u});
}

static void t_a_correction_after_the_event_ended(ctest_t *test) {
    yes_correct(test);
    approval_kit_event(test, APPROVAL_KIT_START, YES_OVER);
    yes_judge(test, &(yes_case){YES_CHANGES, " do not approve this one. Changed since then: the event is over.\n", YES_AT_ONCE, 1u, 0u});
}

static void t_a_correction_while_the_event_is_hidden(ctest_t *test) {
    yes_correct(test);
    approval_kit_event(test, APPROVAL_KIT_START, YES_HIDDEN);
    yes_judge(test, &(yes_case){YES_CHANGES, "\nhidden: the event is hidden in the calendar, but this post is still online.", YES_AT_ONCE, 1u, 0u});
}

static void t_a_changed_destination_leaves_the_message(ctest_t *test) {
    yes_correct(test);
    approval_kit_move_place(test);
    yes_judge(test, &(yes_case){YES_LEFT, " then change it there by hand.\n", YES_NOTHING, 0u, 0u});
}

static void t_a_channel_by_hand_leaves_the_message(ctest_t *test) {
    yes_correct(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    yes_judge(test, &(yes_case){YES_LEFT, " then change it there by hand.\n", YES_NOTHING, 0u, 0u});
}

static void t_a_pending_deletion_is_not_a_change(ctest_t *test) {
    yes_live(test, YES_CAN_BOTH);
    yes_switch(test, 0);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    yes_edit(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("stays online as it is"));
    CHECK(test, !approval_kit_says("the message online changes") && !approval_kit_says("the change goes out"));
    yes_says(test, "\nonline: the post was withdrawn and its message is being taken down. What you approve now goes out as a new post.\n");
    CHECK_EQ_U64(test, yes_calls_after(test), 0);
}

static void yes_withdrawn(ctest_t *test) {
    yes_live(test, EDITORIAL_CHAN_CAN_EDIT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    yes_edit(test);
}

static void t_a_withdrawn_post_is_wanted_again(ctest_t *test) {
    yes_withdrawn(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    yes_says(test, YES_WITHDRAWN);
    yes_says(test, YES_WANTED);
    yes_says(test, YES_AT_ONCE);
    CHECK_EQ_U64(test, yes_calls_after(test), 1);
}

static void t_a_withdrawn_post_by_hand_is_not_promised(ctest_t *test) {
    yes_withdrawn(test);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("changes the live message"));
    yes_says(test, YES_WITHDRAWN);
    yes_says(test, YES_NOTHING);
    CHECK_EQ_U64(test, yes_calls_after(test), 0);
}

static void yes_ended(ctest_t *test, uint16_t flags, bool is_removed) {
    yes_live(test, flags);
    if (is_removed) approval_kit_remove_event(test);
    else approval_kit_event(test, APPROVAL_KIT_START, YES_CANCELLED);
    yes_edit(test);
}

static void yes_judge_ended(ctest_t *test, const char *online, const char *after, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("does not go out"));
    yes_says(test, online);
    yes_says(test, after);
    CHECK(test, (after != YES_NOTHING) == approval_kit_says(YES_WANTED));
    CHECK_EQ_U64(test, yes_calls_after(test), calls);
}

static void t_an_ended_event_still_takes_a_correction(ctest_t *test) {
    yes_ended(test, EDITORIAL_CHAN_CAN_EDIT, false);
    yes_judge_ended(test, YES_ENDED, YES_AT_ONCE, 1u);
    yes_ended(test, EDITORIAL_CHAN_CAN_EDIT, true);
    yes_judge_ended(test, YES_GONE, YES_AT_ONCE, 1u);
}

static void t_an_ended_event_waits_for_the_switch(ctest_t *test) {
    yes_ended(test, EDITORIAL_CHAN_CAN_EDIT, false);
    yes_switch(test, 0);
    yes_judge_ended(test, YES_ENDED, "\nafter approve: nothing goes out while publishing is switched off;", 0u);
}

static void t_an_ended_event_by_hand_says_no_refusal(ctest_t *test) {
    yes_ended(test, EDITORIAL_CHAN_CAN_EDIT, false);
    approval_kit_mode(test, EDITORIAL_MODE_MANUAL);
    yes_judge_ended(test, YES_ENDED, YES_NOTHING, 0u);
}

static void yes_judge_refused(ctest_t *test) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && !approval_kit_says("goes out as a new post"));
    yes_says(test, "\nonline: the post was withdrawn and its message is being taken down.\n");
    CHECK(test, !approval_kit_approve(test));
}

static void t_a_refused_text_is_no_new_post(ctest_t *test) {
    yes_live(test, YES_CAN_BOTH);
    yes_switch(test, 0);
    approval_kit_remove_event(test);
    yes_edit(test);
    yes_judge_refused(test);
    yes_live(test, YES_CAN_BOTH);
    yes_switch(test, 0);
    approval_kit_event(test, APPROVAL_KIT_START, YES_CANCELLED);
    yes_edit(test);
    yes_judge_refused(test);
}

CTEST_SUITE("posting_yes_online",
            {"a_new_post_has_no_row", t_a_new_post_has_no_row},
            {"a_correction_changes_the_message", t_a_correction_changes_the_message},
            {"a_correction_waits_for_the_switch", t_a_correction_waits_for_the_switch},
            {"a_correction_after_the_event_moved", t_a_correction_after_the_event_moved},
            {"a_correction_after_the_event_ended", t_a_correction_after_the_event_ended},
            {"a_correction_while_the_event_is_hidden", t_a_correction_while_the_event_is_hidden},
            {"a_changed_destination_leaves_the_message", t_a_changed_destination_leaves_the_message},
            {"a_channel_by_hand_leaves_the_message", t_a_channel_by_hand_leaves_the_message},
            {"a_pending_deletion_is_not_a_change", t_a_pending_deletion_is_not_a_change},
            {"a_withdrawn_post_is_wanted_again", t_a_withdrawn_post_is_wanted_again},
            {"a_withdrawn_post_by_hand_is_not_promised", t_a_withdrawn_post_by_hand_is_not_promised},
            {"an_ended_event_still_takes_a_correction", t_an_ended_event_still_takes_a_correction},
            {"an_ended_event_waits_for_the_switch", t_an_ended_event_waits_for_the_switch},
            {"an_ended_event_by_hand_says_no_refusal", t_an_ended_event_by_hand_says_no_refusal},
            {"a_refused_text_is_no_new_post", t_a_refused_text_is_no_new_post})
