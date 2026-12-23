#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { OWN_BOT = 1, OWN_SOON = POSTING_BENCH_START_UTC + 50, OWN_MOVE_S = 3600, OWN_PUBLISHED = 1, OWN_HIDDEN = 4, OWN_TEXT_BYTES = 14,
       OWN_TICK_S = 2, OWN_TO_THE_START_S = 6300 };

static const char OWN_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char OWN_FITS[] = ",\"outcome\":\"online\"";

static _Alignas(8) unsigned char own_room[sizeof(editorial_draft_wanted) + OWN_TEXT_BYTES];

static void own_draft(ctest_t *test) {
    editorial_draft_wanted draft = {.event_start_utc = APPROVAL_KIT_START, .revision = 1, .editor = APPROVAL_KIT_PERSON,
                                    .text_bytes = OWN_TEXT_BYTES, .channel = OWN_BOT, .brand = 1, .lang = {'e', 'n'},
                                    .origin = EDITORIAL_ORIGIN_PERSON, .actor = EDITORIAL_ORIGIN_PERSON};
    posting_bench_id(draft.post_id, 0x10u, APPROVAL_KIT_EVENT);
    posting_bench_id(draft.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(own_room, &draft, sizeof draft);
    memcpy(own_room + sizeof draft, "Come and dance", OWN_TEXT_BYTES);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_DRAFT_WANTED, own_room, sizeof own_room), EVSTEP_DONE);
}

static void own_go_live(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)OWN_SOON);
    approval_kit_open(test, OWN_BOT, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, OWN_PUBLISHED);
    approval_kit_name(test, "Winter Show");
    own_draft(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, OWN_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void own_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3; round++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, OWN_TICK_S), EVSTEP_DONE);
    }
}

static bool own_is_asked(ctest_t *test) {
    own_wait(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(" kind=pub_attention ") && approval_kit_says(" reason=the event of a live post changed");
}

static bool own_resolve_of(ctest_t *test, uint32_t revision, const char *more) {
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    char args[160];
    char hex[33];
    (void)publications_key(approval_kit_post()->post_id, revision, OWN_BOT, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) (void)snprintf(hex + 2u * index, 3u, "%02x", (unsigned)pub_id[index]);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"%s}", hex, more);
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool own_resolve(ctest_t *test, const char *more) { return own_resolve_of(test, 1u, more); }

static void t_an_unchanged_event_asks_nothing(ctest_t *test) {
    own_go_live(test);
    CHECK(test, !own_is_asked(test));
    CHECK(test, !own_resolve(test, OWN_FITS));
}

static void t_a_new_name_asks_and_a_person_says_it_fits(ctest_t *test) {
    own_go_live(test);
    approval_kit_name(test, "Winter Ball");
    CHECK(test, own_is_asked(test));
    CHECK(test, approval_kit_says("if the text online still fits, call resolve with outcome \"online\" and pub_id "));
    CHECK(test, own_resolve(test, "") && approval_kit_says("if it still fits, call resolve with outcome \"online\""));
    CHECK(test, own_is_asked(test));
    CHECK(test, own_resolve(test, OWN_FITS) && approval_kit_says("Noted: the text online still fits its event."));
    CHECK(test, !own_is_asked(test) && approval_kit_says("alerts: 0 "));
}

static void t_a_text_that_fits_stays_answered_after_a_restart(ctest_t *test) {
    own_go_live(test);
    approval_kit_name(test, "Winter Ball");
    CHECK(test, own_is_asked(test) && own_resolve(test, OWN_FITS));
    CHECK(test, !own_is_asked(test));
    approval_kit_restart(test);
    CHECK(test, !own_is_asked(test));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_the_next_change_asks_again(ctest_t *test) {
    own_go_live(test);
    approval_kit_name(test, "Winter Ball");
    CHECK(test, own_is_asked(test));
    CHECK(test, own_resolve(test, OWN_FITS) && !own_is_asked(test));
    approval_kit_event(test, APPROVAL_KIT_START + OWN_MOVE_S, OWN_PUBLISHED);
    CHECK(test, own_is_asked(test));
    CHECK(test, own_resolve(test, OWN_FITS) && !own_is_asked(test));
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_a_new_text_ends_the_question(ctest_t *test) {
    own_go_live(test);
    approval_kit_event(test, APPROVAL_KIT_START + OWN_MOVE_S, OWN_PUBLISHED);
    CHECK(test, own_is_asked(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"One hour later\"") && approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, OWN_LIVE);
    CHECK(test, !own_is_asked(test));
}

static void t_it_does_not_answer_for_a_hidden_event(ctest_t *test) {
    own_go_live(test);
    approval_kit_event(test, APPROVAL_KIT_START, OWN_HIDDEN);
    own_wait(test);
    CHECK(test, !own_resolve(test, OWN_FITS));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("the event is hidden"));
}

static bool own_names_the_address(ctest_t *test) {
    own_wait(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(" kind=pub_attention ") && approval_kit_says(" button_address=changed from ");
}

static void own_change(ctest_t *test, bool is_name) {
    if (is_name) approval_kit_name(test, "Winter Ball");
    else approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    own_wait(test);
}

static void own_refuses_the_old_address(ctest_t *test) {
    CHECK(test, own_names_the_address(test) && !approval_kit_says("if the text online still fits"));
    CHECK(test, !own_resolve(test, OWN_FITS) && approval_kit_says("the button online still leads to the old address"));
    CHECK(test, own_names_the_address(test));
}

static void t_a_changed_address_is_no_text_that_fits(ctest_t *test) {
    for (uint32_t order = 0; order < 2u; order++) {
        own_go_live(test);
        own_change(test, order == 0);
        own_change(test, order != 0);
        own_refuses_the_old_address(test);
        approval_kit_address(test, APPROVAL_KIT_BASE);
        CHECK(test, own_is_asked(test) && own_resolve(test, OWN_FITS));
        CHECK(test, !own_is_asked(test) && approval_kit_says("alerts: 0 "));
        approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
        CHECK(test, own_names_the_address(test));
    }
}

static void t_an_address_after_the_answer_is_told(ctest_t *test) {
    own_go_live(test);
    own_change(test, true);
    CHECK(test, own_resolve(test, OWN_FITS) && !own_is_asked(test));
    own_change(test, false);
    CHECK(test, own_names_the_address(test));
}

static void own_new_text(ctest_t *test, const char *text) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, text));
    CHECK(test, approval_kit_approve(test));
}

static void own_keeps(ctest_t *test, uint16_t flags) {
    const e2e_chan_spec chan = {.channel = OWN_BOT, .mode = 1, .service = OWN_BOT, .flags = flags, .image_max = 4, .outcome_class = 2};
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
}

static void own_correct_and_fit(ctest_t *test) {
    own_go_live(test);
    own_new_text(test, ",\"text\":\"Second text\"");
    approval_kit_run_to_call(test);
    approval_kit_answer(test, OWN_LIVE);
    approval_kit_name(test, "Winter Ball");
    CHECK(test, own_is_asked(test) && own_resolve_of(test, 2u, OWN_FITS));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("place: is online already"));
}

static void t_a_corrected_text_that_fits_is_corrected_again(ctest_t *test) {
    own_correct_and_fit(test);
    own_new_text(test, ",\"text\":\"Third text\"");
    CHECK(test, approval_kit_says("it changes the post that is live"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_FOLLOW_OP), 2);
}

static void t_a_text_that_fits_gets_no_second_post(ctest_t *test) {
    own_correct_and_fit(test);
    own_keeps(test, EDITORIAL_CHAN_CAN_DELETE);
    own_new_text(test, ",\"text\":\"Third text\"");
    CHECK(test, approval_kit_says("it is not sent while the old post is online"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    own_wait(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_an_old_address_names_no_edit_where_none_is_possible(ctest_t *test) {
    own_go_live(test);
    own_change(test, true);
    own_change(test, false);
    own_keeps(test, EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, !own_resolve(test, OWN_FITS) && approval_kit_says("Simple cannot change this post here"));
    CHECK(test, !approval_kit_says("Call edit"));
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, OWN_TO_THE_START_S), EVSTEP_DONE);
    CHECK(test, own_names_the_address(test) && approval_kit_says("; otherwise this row ends with the event"));
}

static void t_a_name_that_came_back_hides_no_address(ctest_t *test) {
    own_go_live(test);
    own_change(test, true);
    approval_kit_name(test, "Winter Show");
    own_change(test, false);
    CHECK(test, own_names_the_address(test));
}

static void t_a_newer_text_is_answered_first(ctest_t *test) {
    own_go_live(test);
    own_change(test, true);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, !own_resolve(test, OWN_FITS) && approval_kit_says("a newer text of this post waits or is on its way"));
    CHECK(test, approval_kit_approve(test) && !own_resolve(test, OWN_FITS));
}

static void t_the_answer_names_a_hidden_event(ctest_t *test) {
    own_go_live(test);
    own_change(test, true);
    approval_kit_event(test, APPROVAL_KIT_START, OWN_HIDDEN);
    own_wait(test);
    CHECK(test, own_resolve(test, OWN_FITS) && approval_kit_says("The event is hidden and the post is still online"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("the event is hidden"));
}

CTEST_SUITE("posting_own_text_system",
            {"a_new_name_asks_and_a_person_says_it_fits", t_a_new_name_asks_and_a_person_says_it_fits},
            {"an_unchanged_event_asks_nothing", t_an_unchanged_event_asks_nothing},
            {"a_text_that_fits_stays_answered_after_a_restart", t_a_text_that_fits_stays_answered_after_a_restart},
            {"the_next_change_asks_again", t_the_next_change_asks_again},
            {"a_new_text_ends_the_question", t_a_new_text_ends_the_question},
            {"a_changed_address_is_no_text_that_fits", t_a_changed_address_is_no_text_that_fits},
            {"an_address_after_the_answer_is_told", t_an_address_after_the_answer_is_told},
            {"a_corrected_text_that_fits_is_corrected_again", t_a_corrected_text_that_fits_is_corrected_again},
            {"a_text_that_fits_gets_no_second_post", t_a_text_that_fits_gets_no_second_post},
            {"an_old_address_names_no_edit_where_none_is_possible", t_an_old_address_names_no_edit_where_none_is_possible},
            {"a_name_that_came_back_hides_no_address", t_a_name_that_came_back_hides_no_address},
            {"a_newer_text_is_answered_first", t_a_newer_text_is_answered_first},
            {"the_answer_names_a_hidden_event", t_the_answer_names_a_hidden_event},
            {"it_does_not_answer_for_a_hidden_event", t_it_does_not_answer_for_a_hidden_event})
