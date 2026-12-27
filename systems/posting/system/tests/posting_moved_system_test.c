#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { MOVED_GOOGLE = 3, MOVED_SOON = POSTING_BENCH_START_UTC + 50, MOVED_LATER_S = 3600,
       MOVED_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

static const char MOVED_ONLINE[] = "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}";
static const char MOVED_NO_RIGHT[] = "{\"error\":{\"code\":403,\"message\":\"not allowed\",\"status\":\"PERMISSION_DENIED\"}}";
static const char MOVED_ALERT[] = " reason=still online, to be deleted there by hand: this channel has another destination since it went out ";
static const char MOVED_GONE[] = " do=delete it there by hand, then call resolve with outcome not_online; until then it counts as online ";

static const char MOVED_CHANGE[] = " do=this channel has another destination since then, so Simple cannot change the old post; if the old text is right, or you"
                                   " correct it there by hand, call reject; if the destination was changed by mistake, set it again with route_ids_set";

static void moved_go_live(ctest_t *test) {
    approval_kit_open(test, MOVED_GOOGLE, MOVED_CAN_BOTH);
    approval_kit_schedule(test, MOVED_GOOGLE, MOVED_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, MOVED_ONLINE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void moved_withdraw(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void moved_no_call_leaves(ctest_t *test, uint32_t calls) {
    approval_kit_run_to_call(test);
    approval_kit_restart(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void moved_alerts_say(ctest_t *test, const char *count, const char *reason, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(count));
    CHECK(test, approval_kit_says(reason));
    CHECK(test, approval_kit_says(step));
}

static void moved_person_closes(ctest_t *test, uint32_t calls) {
    moved_alerts_say(test, "alerts: 1 ", MOVED_ALERT, MOVED_GONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("\nrefused: "));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") && approval_kit_says("call resolve with pub_id="));
    moved_alerts_say(test, "alerts: 1 ", MOVED_ALERT, MOVED_GONE);
    CHECK(test, approval_kit_deleted_by_hand(test));
    moved_alerts_say(test, "alerts: 0 ", "", "");
    moved_no_call_leaves(test, calls);
}

static void moved_refuse(ctest_t *test) {
    e2e_answer_spec answer = {.status = 403u, .exchanged = 1u, .body = MOVED_NO_RIGHT};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3);
}

static void t_moved_refused_deletion_is_not_repeated_at_the_new_place(ctest_t *test) {
    moved_go_live(test);
    moved_withdraw(test, 1);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    moved_refuse(test);
    approval_kit_move_place(test);
    moved_withdraw(test, 2);
    CHECK(test, approval_kit_says("This channel has another destination since the message went out, so Simple does not ask it to delete the"
                                  " message. Delete it there by hand, then call resolve with pub_id="));
    moved_no_call_leaves(test, 2);
    moved_person_closes(test, 2);
}

static void t_moved_live_post_is_not_deleted_at_the_new_place(ctest_t *test) {
    moved_go_live(test);
    approval_kit_move_place(test);
    moved_withdraw(test, 1);
    moved_no_call_leaves(test, 1);
    moved_person_closes(test, 1);
}

static void t_moved_live_post_is_not_changed_at_the_new_place(ctest_t *test) {
    moved_go_live(test);
    approval_kit_move_place(test);
    approval_kit_event(test, APPROVAL_KIT_START + MOVED_LATER_S, 1);
    approval_kit_run_to_call(test);
    moved_alerts_say(test, " kind=pub_attention ", "the old text is still online", MOVED_CHANGE);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("; Simple has changed nothing: this channel has another destination since then, so Simple cannot change the old post"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("place: this channel has another destination since then"));
    moved_no_call_leaves(test, 1);
    moved_alerts_say(test, "alerts: 1 ", " action=reject ",
                     " do=if the old text is right, or you correct it there by hand, call reject; if the destination was");
    moved_alerts_say(test, "alerts: 1 ", " kind=pub_attention ",
                     " reason=Simple has changed nothing: the old post is still online, so the new text was not sent old_message=");
    moved_withdraw(test, 1);
    moved_person_closes(test, 1);
}

static void t_moved_place_that_came_back_is_asked(ctest_t *test) {
    moved_go_live(test);
    approval_kit_move_place(test);
    approval_kit_address(test, APPROVAL_KIT_BASE);
    moved_withdraw(test, 1);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "live99"));
}

static void moved_show_says_online(ctest_t *test, bool online) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("withdrawn"));
    CHECK_EQ_U64(test, approval_kit_says(", the message is still on the channel"), online);
}

static void moved_channel_becomes_manual(ctest_t *test) {
    e2e_chan_spec chan = {.channel = MOVED_GOOGLE, .mode = EDITORIAL_MODE_MANUAL, .service = MOVED_GOOGLE, .image_max = 4};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
}

static void t_moved_queued_deletion_of_a_channel_that_cannot_delete_is_told(ctest_t *test) {
    moved_go_live(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), MOVED_GOOGLE, 0), EVSTEP_DONE);
    moved_withdraw(test, 1);
    moved_channel_becomes_manual(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), MOVED_GOOGLE, 1), EVSTEP_DONE);
    moved_withdraw(test, 1);
    CHECK(test, approval_kit_says("Simple has deleted nothing: it cannot delete posts on this channel any more. Delete the message there by hand,"
                                  " then call resolve with pub_id="));
    moved_show_says_online(test, true);
    moved_no_call_leaves(test, 1);
    moved_alerts_say(test, "alerts: 1 ", " reason=still online: Simple has deleted nothing, delete it there by hand;"
                                        " this channel can no longer delete ", MOVED_GONE);
    CHECK(test, approval_kit_says(" message=live99"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    moved_show_says_online(test, true);
    CHECK(test, approval_kit_deleted_by_hand(test));
    moved_show_says_online(test, false);
    moved_alerts_say(test, "alerts: 0 ", "", "");
}

CTEST_SUITE("posting_moved_system",
            {"queued_deletion_of_a_channel_that_cannot_delete_is_told", t_moved_queued_deletion_of_a_channel_that_cannot_delete_is_told},
            {"refused_deletion_is_not_repeated_at_the_new_place", t_moved_refused_deletion_is_not_repeated_at_the_new_place},
            {"live_post_is_not_deleted_at_the_new_place", t_moved_live_post_is_not_deleted_at_the_new_place},
            {"live_post_is_not_changed_at_the_new_place", t_moved_live_post_is_not_changed_at_the_new_place},
            {"place_that_came_back_is_asked", t_moved_place_that_came_back_is_asked})
