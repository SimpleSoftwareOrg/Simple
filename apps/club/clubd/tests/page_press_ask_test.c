#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum { PAGE_ASK_TEST_ARENA = 131072, PAGE_ASK_FIFTY = 50, PAGE_ASK_POSTS_OFF = 16 };

static unsigned char page_ask_test_arena[PAGE_ASK_TEST_ARENA];

static bool page_ask_open_waiting(const char *lines) {
    return page_ask_start(lines) && page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash) &&
           page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01") == 200 &&
           page_ask_read_number(page_ask_number);
}

static void page_ask_check_card_head(ctest_t *test, const json_value_t *root) {
    core_str_t outcome = {0};
    core_str_t number = {0};
    CHECK(test, json_get_str(json_obj_get(root, core_str_from_cstr("outcome")), &outcome));
    CHECK(test, core_str_eq(outcome, core_str_from_cstr("ask")));
    CHECK(test, json_get_str(json_obj_get(root, core_str_from_cstr("number")), &number) && number.len == 32);
    CHECK(test, !core_str_eq(number, core_str_from_cstr("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa")));
}

static bool page_ask_check_card_fields(ctest_t *test, const json_value_t *root) {
    core_str_t yes_word = {0};
    core_str_t no_word = {0};
    int64_t wait_ms = 0;
    const json_value_t *lines = json_obj_get(root, core_str_from_cstr("lines"));
    page_ask_check_card_head(test, root);
    CHECK(test, json_get_str(json_obj_get(root, core_str_from_cstr("yes")), &yes_word));
    CHECK(test, core_str_eq(yes_word, core_str_from_cstr("Approve for Tg main with the REAL bot")));
    CHECK(test, json_get_str(json_obj_get(root, core_str_from_cstr("no")), &no_word) && core_str_eq(no_word, core_str_from_cstr("Not now")));
    CHECK(test, json_get_i64(json_obj_get(root, core_str_from_cstr("wait_ms")), &wait_ms) && wait_ms == 1500);
    return lines != NULL && json_type(lines) == JSON_ARRAY && json_len(lines) == 6 &&
           json_len(json_obj_get(root, core_str_from_cstr("more"))) == 7;
}

static void t_off_answers_as_today_and_writes_nothing(ctest_t *test) {
    static const char sample_num[] = "000102030405060708090a0b0c0d0e0f";
    page_kit_record before;
    page_kit_record after;
    CHECK(test, page_ask_start(page_ask_off_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK(test, page_kit_stop(&before));
    CHECK(test, page_ask_start(page_ask_off_lines));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    CHECK_EQ_U64(test, page_ask_yes(sample_num, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_no(sample_num, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_next(sample_num, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, page_kit_stop(&after));
    CHECK_EQ_U64(test, after.log_bytes, before.log_bytes);
}

static void t_other_table_actions_stay_refused_when_posting_is_on(ctest_t *test) {
    static const char schedule[] = "{\"tap\":\"posting.schedule\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}";
    static const char notify[] = "{\"tap\":\"notifications.mark_done\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}";
    CHECK(test, page_ask_start(page_ask_on_lines));
    CHECK_EQ_U64(test, page_ask_send(schedule, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    CHECK_EQ_U64(test, page_ask_send(notify, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_button);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_tap_then_yes_approves_once_with_no_event_before_yes(ctest_t *test) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    uint8_t state = 0;
    uint32_t calls_before;
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    calls_before = page_ask_in_log(MCP_CALL_REQUEST_7);
    (void)core_arena_init(&arena, page_ask_test_arena, sizeof page_ask_test_arena);
    CHECK_EQ_I64(test, json_parse(&arena, core_str_from_cstr(page_kit_reply), NULL, (json_output_t){&root, NULL}), JSON_OK);
    CHECK(test, page_ask_check_card_fields(test, root));
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, page_ask_post_state(posts_kit_numbers[POSTS_KIT_WAITING], &state) && state == EDITORIAL_POST_DRAFT);
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ANSWERED), 1);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_CALL_REQUEST_7), calls_before + 1u);
    CHECK(test, page_ask_post_state(posts_kit_numbers[POSTS_KIT_WAITING], &state) && state == EDITORIAL_POST_APPROVED_STATE);
}

static void t_yes_fifty_times_and_after_restart_has_one_effect(ctest_t *test) {
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    for (uint32_t turn = 0; turn < PAGE_ASK_FIFTY; turn++) {
        CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
        CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    }
    CHECK(test, keys_kit_restart());
    page_ask_install_ports();
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ANSWERED), 1);
}

static void t_yes_early_then_after_wait_and_after_five_minutes(ctest_t *test) {
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    page_ask_clock_ms += 1;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"early\",\"words\":\"Wait a moment before you press Approve.\"}");
    page_ask_clock_ms += 1499;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"early\",\"words\":\"Wait a moment before you press Approve.\"}");
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    page_ask_clock_ms += 300001;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_no_closes_and_next_acts_like_gone(ctest_t *test) {
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    CHECK_EQ_U64(test, page_ask_next(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_no(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"closed\"}");
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_another_persons_number_matches_unknown_and_leaves_owners_open(ctest_t *test) {
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_no(page_ask_number, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 1);
}

static void t_edit_between_tap_and_yes_is_refused(ctest_t *test) {
    uint8_t state = 0;
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    CHECK(test, page_ask_edit_text(posts_kit_numbers[POSTS_KIT_WAITING], "Changed wording before yes."));
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"refused\",\"words\":\"Not done. It may have changed meanwhile: load the page again.\"}");
    CHECK(test, page_ask_post_state(posts_kit_numbers[POSTS_KIT_WAITING], &state) && state == EDITORIAL_POST_DRAFT);
}

static void t_edit_away_and_back_is_still_refused(ctest_t *test) {
    uint8_t state = 0;
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    CHECK(test, page_ask_edit_text(posts_kit_numbers[POSTS_KIT_WAITING], "Temporary different wording."));
    CHECK(test, page_ask_edit_text(posts_kit_numbers[POSTS_KIT_WAITING], posts_kit_texts[POSTS_KIT_WAITING]));
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"refused\",\"words\":\"Not done. It may have changed meanwhile: load the page again.\"}");
    CHECK(test, page_ask_post_state(posts_kit_numbers[POSTS_KIT_WAITING], &state) && state == EDITORIAL_POST_DRAFT);
}

static void t_revoked_approver_right_is_refused_by_tool(ctest_t *test) {
    uint8_t state = 0;
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    CHECK(test, posts_kit_call("\"action\":\"approvers_set\",\"person\":1,\"enabled\":false"));
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"refused\",\"words\":\"Not done. It may have changed meanwhile: load the page again.\"}");
    CHECK(test, page_ask_post_state(posts_kit_numbers[POSTS_KIT_WAITING], &state) && state == EDITORIAL_POST_DRAFT);
}

static void t_posts_page_off_between_tap_and_yes_refuses_without_event(ctest_t *test) {
    CHECK(test, page_ask_open_waiting(page_ask_on_lines));
    clubd_plan_off_set(PAGE_ASK_POSTS_OFF);
    page_ask_clock_ms += 1500;
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, page_ask_no_question);
    clubd_plan_off_set(0);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_viewer_cannot_tap_yes_or_no(ctest_t *test) {
    static const char sample_num[] = "000102030405060708090a0b0c0d0e0f";
    CHECK(test, page_ask_start_with_viewer(page_ask_on_lines));
    CHECK(test, page_ask_compute_hash(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash));
    CHECK_EQ_U64(test, page_ask_tap_post(posts_kit_numbers[POSTS_KIT_WAITING], page_ask_hash, "service_reader"), 403);
    CHECK_EQ_U64(test, page_ask_yes(sample_num, "service_reader"), 403);
    CHECK_EQ_U64(test, page_ask_no(sample_num, "service_reader"), 403);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

CTEST_SUITE("clubd_page_press_ask",
            {"off_answers_as_today_and_writes_nothing", t_off_answers_as_today_and_writes_nothing},
            {"other_table_actions_stay_refused_when_posting_is_on", t_other_table_actions_stay_refused_when_posting_is_on},
            {"tap_then_yes_approves_once_with_no_event_before_yes", t_tap_then_yes_approves_once_with_no_event_before_yes},
            {"yes_fifty_times_and_after_restart_has_one_effect", t_yes_fifty_times_and_after_restart_has_one_effect},
            {"yes_early_then_after_wait_and_after_five_minutes", t_yes_early_then_after_wait_and_after_five_minutes},
            {"no_closes_and_next_acts_like_gone", t_no_closes_and_next_acts_like_gone},
            {"another_persons_number_matches_unknown_and_leaves_owners_open", t_another_persons_number_matches_unknown_and_leaves_owners_open},
            {"edit_between_tap_and_yes_is_refused", t_edit_between_tap_and_yes_is_refused},
            {"edit_away_and_back_is_still_refused", t_edit_away_and_back_is_still_refused},
            {"revoked_approver_right_is_refused_by_tool", t_revoked_approver_right_is_refused_by_tool},
            {"posts_page_off_between_tap_and_yes_refuses_without_event", t_posts_page_off_between_tap_and_yes_refuses_without_event},
            {"viewer_cannot_tap_yes_or_no", t_viewer_cannot_tap_yes_or_no})
