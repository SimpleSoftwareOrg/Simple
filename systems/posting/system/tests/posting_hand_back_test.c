#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { BACK_BOT = 1, BACK_CAN_BOTH = 3, BACK_AT = POSTING_BENCH_START_UTC + 900, BACK_PACK_ARGS = 80 };

static const char BACK_LINE[] = "Winter Show: on ";
static const char BACK_STOP[] = "; to stop it call withdraw with post_id=10000000000000000000000000000029\n";
static const char BACK_STAYS[] = "These posts do not go out by themselves, because their time came before:\nWinter Show: its time was ";
static const char BACK_WHY[] = "reason=its time came while the channel was worked by hand";

static void back_owner(ctest_t *test) {
    static const char words[] = "Ownerowner@example.test";
    static _Alignas(8) unsigned char room[sizeof(people_added) + sizeof words];
    const people_added person = {.person = APPROVAL_KIT_PERSON, .name_bytes = 5, .email_bytes = sizeof words - 6u};
    const people_owners_seeded owners = {.count = 1, .email_1_bytes = sizeof words - 6u};
    memcpy(room, &person, sizeof person);
    memcpy(room + sizeof person, words, sizeof words - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_ADDED, room,
                                            (uint32_t)(sizeof person + sizeof words - 1u)), EVSTEP_DONE);
    memcpy(room, &owners, sizeof owners);
    memcpy(room + sizeof owners, words + 5, sizeof words - 6u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, room,
                                            (uint32_t)(sizeof owners + sizeof words - 6u)), EVSTEP_DONE);
}

static bool back_and_on(ctest_t *test, uint8_t mode, bool is_taken) {
    if (mode == EDITORIAL_MODE_API) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), BACK_BOT, 1u), EVSTEP_DONE);
    return is_taken;
}

static bool back_switch(ctest_t *test, uint8_t mode) {
    char args[96];
    (void)snprintf(args, sizeof args, "{\"channel\":1,\"mode\":%u,\"enabled\":true,\"lang_count\":1,\"name\":\"chan\"}", (unsigned)mode);
    return back_and_on(test, mode, approval_kit_tool(test, EDITORIAL_SETUP_TOOL_FIRST + 1u, args));
}

static bool back_desc(ctest_t *test, uint8_t mode) {
    char args[420];
    (void)snprintf(args, sizeof args, "{\"channel\":1,\"mode\":%u,\"outcome_class\":2,\"service\":%u,\"enabled\":true,\"image_rule\":3,"
                                      "\"image_max\":4,\"flags\":3,\"media_formats\":1,\"text_max_chars\":2200,\"caption_max_chars\":1024,"
                                      "\"image_max_bytes\":5242880,\"sched_max_s\":86400,\"langs\":[\"en\"],\"name\":\"chan\"}",
                   (unsigned)mode, mode == EDITORIAL_MODE_API ? 1u : 0u);
    return back_and_on(test, mode, approval_kit_tool(test, EDITORIAL_SETUP_TOOL_FIRST + 2u, args));
}

static void back_open(ctest_t *test) {
    approval_kit_open(test, BACK_BOT, BACK_CAN_BOTH);
    back_owner(test);
    approval_kit_schedule(test, BACK_BOT, BACK_AT);
    CHECK(test, back_switch(test, EDITORIAL_MODE_MANUAL) && !approval_kit_says("by themselves"));
}

static void back_settles(ctest_t *test, uint32_t calls) {
    for (uint32_t turn = 0; turn < 4u; turn++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_hand_back_names_what_goes_out(ctest_t *test) {
    back_open(test);
    CHECK(test, back_switch(test, EDITORIAL_MODE_API) && approval_kit_says("Updated channel.\n"));
    CHECK(test, approval_kit_says(BACK_LINE) && approval_kit_says(BACK_STOP));
    CHECK(test, approval_kit_says("Publishing is switched off on this channel now. To switch it on call switch_set: it shows first what goes out.\n"));
    CHECK(test, back_switch(test, EDITORIAL_MODE_API) && !approval_kit_says("by themselves"));
    back_settles(test, 1);
}

static void t_hand_back_the_named_step_stops_the_post(ctest_t *test) {
    back_open(test);
    CHECK(test, back_switch(test, EDITORIAL_MODE_API));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    back_settles(test, 0);
}

static void back_place(ctest_t *test, const char *chat) {
    static _Alignas(8) unsigned char room[sizeof(editorial_route_ids_set) + 20u];
    const uint32_t used = (uint32_t)strlen(chat);
    const editorial_route_ids_set ids = {.channel = BACK_BOT, .id_count = used != 0, .kinds = {used != 0 ? EDITORIAL_ROUTE_ID_CHAT : 0},
                                         .len_0 = (uint8_t)used};
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, chat, used);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_IDS_SET, room, (uint32_t)sizeof ids + used), EVSTEP_DONE);
}

static void back_asks_for_the_destination(ctest_t *test) {
    CHECK(test, approval_kit_says("These posts have no destination and go out by themselves once one is set (alerts names the call)"));
    CHECK(test, approval_kit_says("if a person already posted one of them there, stop it") && approval_kit_says(BACK_STOP));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("action=route_ids_set"));
}

static void back_no_place(ctest_t *test, bool is_stopped) {
    approval_kit_open(test, BACK_BOT, BACK_CAN_BOTH);
    back_owner(test);
    back_place(test, "");
    approval_kit_schedule(test, BACK_BOT, BACK_AT);
    CHECK(test, back_switch(test, EDITORIAL_MODE_MANUAL) && back_switch(test, EDITORIAL_MODE_API));
    back_asks_for_the_destination(test);
    if (is_stopped) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    back_place(test, "-1009998887776");
    back_settles(test, is_stopped ? 0 : 1);
}

static void t_hand_back_a_post_without_a_destination_goes_once_one_is_set(ctest_t *test) {
    back_no_place(test, false);
}

static void t_hand_back_a_post_without_a_destination_can_be_stopped(ctest_t *test) {
    back_no_place(test, true);
}

static void back_quiet_day(ctest_t *test, uint16_t kind) {
    const editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, BACK_AT)};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), kind, &date, sizeof date), EVSTEP_DONE);
}

static void t_hand_back_a_post_on_a_quiet_day_is_named_as_held(ctest_t *test) {
    back_open(test);
    back_quiet_day(test, EDITORIAL_RULE_QUIET_DATE_SET);
    CHECK(test, back_switch(test, EDITORIAL_MODE_API) && approval_kit_says(", held while its day is quiet") && approval_kit_says(BACK_STOP));
    back_settles(test, 0);
    back_quiet_day(test, EDITORIAL_RULE_QUIET_DATE_REMOVED);
    back_settles(test, 1);
}

static void t_hand_back_what_was_due_before_waits_for_a_person(ctest_t *test) {
    back_open(test);
    simclock_advance(&approval_kit_bench()->clock, 1000u * 1000u);
    CHECK(test, back_switch(test, EDITORIAL_MODE_API) && !approval_kit_says("by themselves once"));
    CHECK(test, approval_kit_says(BACK_STAYS) && approval_kit_says("to send it after all call schedule with at=\"now\""));
    back_settles(test, 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(BACK_WHY));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    back_settles(test, 1);
}

static void back_rows_name(ctest_t *test, const char *call) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alert kind=manual_pack") && approval_kit_says(call));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("action=manual_posted") && approval_kit_says(call));
    CHECK(test, approval_kit_says("that does not send this post"));
}

static bool back_first_side(ctest_t *test, bool is_descriptor_left) {
    return is_descriptor_left ? back_switch(test, EDITORIAL_MODE_API) : back_desc(test, EDITORIAL_MODE_API);
}

static void back_pack_is_made(ctest_t *test) {
    simclock_advance(&approval_kit_bench()->clock, 1000u * 1000u);
    back_settles(test, 0);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 1u);
}

static void back_first_side_says_who_holds_it(ctest_t *test, bool is_descriptor_left, const char *call) {
    CHECK(test, back_first_side(test, is_descriptor_left));
    CHECK(test, approval_kit_says("Mode that counts: by hand") && approval_kit_says(call));
    CHECK(test, !approval_kit_says("by themselves"));
}

static void back_second_side_ends_it(ctest_t *test, bool is_descriptor_left) {
    CHECK(test, back_first_side(test, !is_descriptor_left));
    CHECK(test, approval_kit_says("Mode that counts: API") && approval_kit_says(BACK_STAYS));
    CHECK(test, !approval_kit_says("go out by themselves once"));
    back_settles(test, 0);
}

static void back_one_side_is_not_enough(ctest_t *test, bool is_descriptor_left, const char *call) {
    back_open(test);
    CHECK(test, back_desc(test, EDITORIAL_MODE_MANUAL));
    CHECK(test, approval_kit_says("Mode that counts: by hand, a person posts.\n"));
    back_first_side_says_who_holds_it(test, is_descriptor_left, call);
    back_pack_is_made(test);
    back_rows_name(test, call);
    back_second_side_ends_it(test, is_descriptor_left);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says(call));
}

static void t_hand_back_only_both_sides_end_it(ctest_t *test) {
    back_one_side_is_not_enough(test, true, "call posting_channel_desc_set with channel=1, mode=1, its service");
    back_one_side_is_not_enough(test, false, "call posting_channel_set with channel=1, mode=1 and its other values");
}

static void t_hand_back_what_was_due_now_waits_for_a_person(ctest_t *test) {
    approval_kit_open(test, BACK_BOT, BACK_CAN_BOTH);
    back_owner(test);
    CHECK(test, back_switch(test, EDITORIAL_MODE_MANUAL) && approval_kit_says("No post is due there now.\n"));
    approval_kit_open(test, BACK_BOT, BACK_CAN_BOTH);
    back_owner(test);
    approval_kit_schedule(test, BACK_BOT, POSTING_BENCH_START_UTC + 50);
    CHECK(test, back_switch(test, EDITORIAL_MODE_MANUAL) && approval_kit_says("1 post that was due is now for a person"));
    back_settles(test, 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("do=post it there by hand"));
}

static void back_open_the_pack(ctest_t *test) {
    static _Alignas(8) unsigned char room[sizeof(call_request) + BACK_PACK_ARGS];
    char args[BACK_PACK_ARGS] = "{\"pub_id\":\"";
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    call_request request = {.ticket = {.conn = 9100, .person = APPROVAL_KIT_PERSON, .tool = ASSIST_MANUAL_TOOL_FIRST + ASSIST_MANUAL_ACTION_PACK,
                                       .caller = CALL_CALLER_PERSON},
                            .starts = 1, .address = {.system = 1, .slot = ASSIST_SCOPE}};
    CHECK(test, publications_key(approval_kit_post()->post_id, 1u, BACK_BOT, pub_id));
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(args + 11u + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    memcpy(args + 43, "\"}", 2u);
    request.args_bytes = 45u;
    memcpy(room, &request, sizeof request);
    memcpy(room + sizeof request, args, 45u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALL_REQUEST_7, room, (uint32_t)sizeof request + 45u), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(approval_kit_bench(), ASSIST_CALL_REPLY), 1);
}

static void t_hand_back_an_opened_pack_needs_a_new_yes(ctest_t *test) {
    back_open(test);
    back_settles(test, 0);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    back_open_the_pack(test);
    CHECK(test, back_switch(test, EDITORIAL_MODE_API) && !approval_kit_says("by themselves once"));
    CHECK(test, approval_kit_says(BACK_STAYS) && approval_kit_says("a person posts it there by hand, then calls manual_posted"));
    back_settles(test, 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=manual_pack"));
}

static void t_hand_back_a_change_approved_meanwhile_is_not_sent(ctest_t *test) {
    approval_kit_open(test, BACK_BOT, BACK_CAN_BOTH);
    back_owner(test);
    approval_kit_schedule(test, BACK_BOT, BACK_AT);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":{\"message_id\":42}}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\"") && back_switch(test, EDITORIAL_MODE_MANUAL));
    CHECK(test, approval_kit_approve(test) && approval_kit_says("; it is not sent, because this channel is worked by hand now"));
    back_settles(test, 1);
    CHECK(test, back_switch(test, EDITORIAL_MODE_API) && approval_kit_says("\nWinter Show: its new text was not sent; show names the next step"));
    back_settles(test, 1);
}

CTEST_SUITE("posting_hand_back",
            {"names_what_goes_out", t_hand_back_names_what_goes_out},
            {"the_named_step_stops_the_post", t_hand_back_the_named_step_stops_the_post},
            {"a_post_without_a_destination_goes_once_one_is_set", t_hand_back_a_post_without_a_destination_goes_once_one_is_set},
            {"a_post_without_a_destination_can_be_stopped", t_hand_back_a_post_without_a_destination_can_be_stopped},
            {"a_post_on_a_quiet_day_is_named_as_held", t_hand_back_a_post_on_a_quiet_day_is_named_as_held},
            {"what_was_due_before_waits_for_a_person", t_hand_back_what_was_due_before_waits_for_a_person},
            {"only_both_sides_end_it", t_hand_back_only_both_sides_end_it},
            {"what_was_due_now_waits_for_a_person", t_hand_back_what_was_due_now_waits_for_a_person},
            {"a_change_approved_meanwhile_is_not_sent", t_hand_back_a_change_approved_meanwhile_is_not_sent},
            {"an_opened_pack_needs_a_new_yes", t_hand_back_an_opened_pack_needs_a_new_yes})
