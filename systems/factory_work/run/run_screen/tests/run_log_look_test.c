#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { NEWEST = 1001, OTHER_ISSUE = 577, OUT_BYTES = 4096, PRESSED = 77, MINUTE = 60 };

static char out_room[OUT_BYTES + 1];
static run_screen_cursor cursor;

static void press(uint64_t run_id) {
    ev_head head = {.time_us = LOOK_KIT_SECOND, .seq = PRESSED};
    run_show_asked asked = {.run_id = run_id, .what = RUN_SHOW_LOG};
    run_screen_view_on_show_asked(&look_kit_view, &head, &asked);
}

static run_ledger_row *open_two(void) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_RUNNING);
    look_kit_ledger.limit = RUN_RUNS_MAX;
    look_kit_ledger.used = 2;
    row[1] = *row;
    row[1].run_id = NEWEST;
    row[1].issue = OTHER_ISSUE;
    look_kit_view.run_id = NEWEST;
    look_kit_view.now_us = (int64_t)(MINUTE + 1) * LOOK_KIT_SECOND;
    run_screen_forget(&cursor);
    return row;
}

static run_ledger_row *open_page(void) {
    run_ledger_row *row = open_two();
    press(LOOK_KIT_RUN);
    return row;
}

static bool shows(const char *part) {
    return look_kit_emits() && look_kit_has(part);
}

static void arrives(uint64_t run_id, uint64_t first, const char *line) {
    run_output_window window = {.run_id = run_id, .first = first, .total = first + 1u, .count = 1, .stream = RUN_SCREEN_STREAM,
                                .status = RUN_OUTPUT_WHOLE, .text_bytes = strlen(line) & UINT32_MAX};
    run_screen_merge(&look_kit_view, &window, (const unsigned char *)line);
}

static bool sends(const char *lines) {
    run_screen_out out = {.bytes = out_room, .cap = OUT_BYTES, .room = OUT_BYTES};
    if (run_screen_append(&look_kit_view, &cursor, &out) != RUN_SCREEN_SAID_UNIT) return lines == NULL;
    out_room[out.len] = '\0';
    return lines != NULL && strstr(out_room, lines) != NULL;
}

static void t_a_late_window_never_reaches_the_other_page(ctest_t *test) {
    (void)open_two();
    arrives(NEWEST, 0, "b1\n");
    CHECK(test, sends("\"lines\":[\"b1\"]"));
    press(LOOK_KIT_RUN);
    arrives(NEWEST, 1, "b2\n");
    CHECK(test, sends("\"clear\":true,\"lines\":[]"));
    arrives(LOOK_KIT_RUN, 0, "a1\n");
    CHECK(test, sends("\"lines\":[\"a1\"]"));
    press(0);
    arrives(LOOK_KIT_RUN, 1, "a2\n");
    CHECK(test, sends("\"clear\":true,\"lines\":[]"));
    arrives(NEWEST, 1, "b2\n");
    CHECK(test, sends("\"lines\":[\"b2\"]") && sends(NULL));
}

static void t_a_quick_way_there_and_back_repeats_no_line(ctest_t *test) {
    (void)open_two();
    arrives(NEWEST, 0, "b1\n");
    CHECK(test, sends("\"lines\":[\"b1\"]"));
    press(LOOK_KIT_RUN);
    press(0);
    CHECK(test, sends(NULL));
    arrives(NEWEST, 0, "b1\n");
    CHECK(test, sends(NULL));
    arrives(NEWEST, 1, "b2\n");
    CHECK(test, sends("\"lines\":[\"b2\"]") && strstr(out_room, "clear") == NULL);
}

static void t_a_key_is_hidden_on_the_page_too(ctest_t *test) {
    (void)open_page();
    arrives(LOOK_KIT_RUN, 0, "use sk-abcdefghijklmnopqrstuvwxyz0123456789 now\n");
    CHECK(test, sends("***") && strstr(out_room, "sk-") == NULL && strstr(out_room, "0123456789") == NULL);
}

static void t_the_row_opens_the_log(ctest_t *test) {
    (void)open_two();
    CHECK(test, shows("\"children\":[\"other_text\",\"other_log\",\"other_stops\"]"));
    CHECK(test, look_kit_has("{\"event\":{\"name\":\"log\",\"context\":{\"run\":{\"@path\":\"id\"}}}}"));
    CHECK(test, look_kit_has("\"t\":\"Run 1000, issue #576: Running, 1 min 0 s\""));
}

static void t_the_page_has_the_run_its_log_stop_and_close(ctest_t *test) {
    (void)open_page();
    CHECK(test, shows("\"title\":\"Log of run 1000, #576: Running\"") && look_kit_has("\"children\":[\"patch_card\"]"));
    CHECK(test, look_kit_has("[\"patch_title\",\"patch_lines\",\"run_log_area\"]"));
    CHECK(test, look_kit_has("\"maxLines\":40,\"followTail\":true,\"diff\":false") && look_kit_checks_known_values(true));
}

static void t_the_page_says_the_time_and_who_waits(ctest_t *test) {
    CHECK(test, open_page() != NULL && look_kit_emits());
    CHECK(test, look_kit_has("[\"patch_buttons\",\"patch_facts\",\"patch_note\"]") && look_kit_has("[\"patch_close\",\"patch_stop\"]"));
    CHECK(test, look_kit_has("\"stop\":true"));
    CHECK(test, look_kit_has("\"facts\":\"1 min 0 s. Issue #576, 0 tokens.\",\"note\":\"The log of run 1001 is not followed while this page is open.\""));
    CHECK(test, look_kit_has("\"words\":\"\"") && look_kit_has("\"name\":\"\""));
}

static void t_a_title_with_signs_is_shown_as_it_is(ctest_t *test) {
    (void)open_page();
    look_kit_list("576\tUse `a_b` and *c*\n", 1u);
    CHECK(test, shows("Issue #576 Use `a_b` and *c*, 0 tokens.\""));
    CHECK(test, look_kit_has("{\"id\":\"patch_facts\",\"component\":\"Text\",\"text\":{\"@path\":\"/patch/facts\"},\"juiVerbatim\":true}"));
}

static void t_a_stopped_run_can_not_be_stopped_twice(ctest_t *test) {
    run_ledger_row *row = open_page();
    row->halt = RUN_HALT_PERSON;
    CHECK(test, shows("Log of run 1000, #576: Stopping") && look_kit_has("\"stop\":false") && look_kit_has("[\"patch_close\",\"patch_stop\"]"));
}

static void ends(run_ledger_row *row, uint8_t phase) {
    row->phase = phase;
    row->ended_us = 2 * LOOK_KIT_SECOND;
}

static void t_the_page_stays_and_says_how_the_run_ended(ctest_t *test) {
    run_ledger_row *row = open_page();
    ends(row, RUN_PHASE_READY);
    row->verdict = RUN_PATCH_GOOD;
    row->outcome = RUN_AGENT_SUCCESS;
    CHECK(test, shows("Log of run 1000, #576: Ready") && look_kit_has("[\"patch_close\"]") && look_kit_has("\"publish\":false"));
    CHECK(test, !look_kit_has("\"patch_end\"]") && look_kit_has("\"facts\":\"1 s. Issue #576, 0 tokens"));
    row->outcome = RUN_AGENT_TIMEOUT;
    row->cause = RUN_AGENT_CAUSE_WALL;
    CHECK(test, shows("Log of run 1000, #576: Not finished: the agent ran out of time"));
    ends(row, RUN_PHASE_FAILED);
    row->stage = RUN_STAGE_CLONE;
    row->reason = 1;
    CHECK(test, shows("\"note\":\"Reason: cloning failed: ") && look_kit_has(". The log of run 1001 is not followed") && look_kit_has("[\"patch_close\"]"));
}

static void reads(uint64_t next, uint64_t total) {
    look_kit_view.log_count = 12;
    look_kit_view.next = next;
    look_kit_view.total = total;
}

static void t_the_page_says_how_much_of_the_log_is_read(ctest_t *test) {
    run_ledger_row *row = open_page();
    reads(64, 100);
    CHECK(test, shows("\"note\":\"Reading the log: 12 of 48 lines. The log of run 1001 is not followed while this page is open.\""));
    ends(row, RUN_PHASE_FAILED);
    CHECK(test, shows("\"note\":\"Reading the log: 12 of 48 lines. Reason: "));
    ends(&row[1], RUN_PHASE_READY);
    row->phase = RUN_PHASE_RUNNING;
    CHECK(test, shows("\"note\":\"Reading the log: 12 of 48 lines.\"") && look_kit_has("[\"patch_buttons\",\"patch_facts\",\"patch_note\"]"));
    reads(100, 100);
    CHECK(test, look_kit_emits() && !look_kit_has("Reading the log"));
}

static void t_the_card_says_it_after_a_close(ctest_t *test) {
    (void)open_two();
    reads(64, 100);
    CHECK(test, shows("\"facts\":\"Issue #577\",\"spent\":\"0 tokens. Reading the log: 12 of 48 lines\""));
    reads(100, 100);
    CHECK(test, shows("0 tokens\"") && !look_kit_has("Reading the log"));
}

static void two_come_of_three(uint64_t total) {
    run_output_window window = {.run_id = NEWEST, .total = total, .count = 2, .stream = RUN_SCREEN_STREAM, .status = RUN_OUTPUT_CUT,
                                .text_bytes = 4};
    window.first = run_screen_ask_from(&look_kit_view, total);
    run_screen_merge(&look_kit_view, &window, (const unsigned char *)"a\nb\n");
}

static uint32_t come(uint32_t from, uint32_t until) {
    uint32_t said = 0;
    for (uint32_t second = from; second <= until; second++) {
        two_come_of_three(3u * second);
        if (shows("Reading the log")) said++;
    }
    return said;
}

static void t_a_run_that_is_always_ahead_is_not_called_reading(ctest_t *test) {
    (void)open_two();
    CHECK_EQ_U64(test, come(1u, 23u), 23u);
    CHECK(test, look_kit_has("Reading the log: 46 of 48 lines\""));
    CHECK_EQ_U64(test, come(24u, 46u), 0u);
    CHECK_EQ_U64(test, look_kit_view.log_count, RUN_OUTPUT_LINES_MAX);
    CHECK_EQ_U64(test, look_kit_view.total - look_kit_view.next, 46u);
}

static void t_a_log_that_starts_again_is_read_again(ctest_t *test) {
    (void)open_two();
    (void)come(1u, 46u);
    CHECK_EQ_U64(test, come(47u, 47u), 1u);
    CHECK(test, look_kit_has("Reading the log: 2 of 48 lines\"") && look_kit_view.log_first == 93u);
}

static void t_only_a_working_card_is_said_to_wait(ctest_t *test) {
    run_ledger_row *row = open_page();
    ends(&row[1], RUN_PHASE_READY);
    CHECK(test, shows("[\"patch_buttons\",\"patch_facts\"]") && !look_kit_has("is not followed") && look_kit_has("\"note\":\"\""));
    look_kit_view.patch.run_id = PRESSED;
    CHECK(test, shows("\"title\":\"Log of run 77\"") && look_kit_has("\"facts\":\"This run is no longer listed.\""));
}

static void t_a_refused_stop_stands_on_the_page(ctest_t *test) {
    (void)open_page();
    look_kit_view.verb = RUN_VERB_STOP;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    look_kit_view.refused_run = LOOK_KIT_RUN;
    CHECK(test, shows("[\"patch_buttons\",\"patch_facts\",\"patch_note\",\"run_answer\"]"));
    look_kit_view.refused_run = NEWEST;
    CHECK(test, shows("[\"patch_buttons\",\"patch_facts\",\"patch_note\"]"));
}

CTEST_SUITE("run_log_look",
            {"a_late_window_never_reaches_the_other_page", t_a_late_window_never_reaches_the_other_page},
            {"a_quick_way_there_and_back_repeats_no_line", t_a_quick_way_there_and_back_repeats_no_line},
            {"a_key_is_hidden_on_the_page_too", t_a_key_is_hidden_on_the_page_too},
            {"the_row_opens_the_log", t_the_row_opens_the_log},
            {"the_page_has_the_run_its_log_stop_and_close", t_the_page_has_the_run_its_log_stop_and_close},
            {"the_page_says_the_time_and_who_waits", t_the_page_says_the_time_and_who_waits},
            {"a_title_with_signs_is_shown_as_it_is", t_a_title_with_signs_is_shown_as_it_is},
            {"a_stopped_run_can_not_be_stopped_twice", t_a_stopped_run_can_not_be_stopped_twice},
            {"the_page_stays_and_says_how_the_run_ended", t_the_page_stays_and_says_how_the_run_ended},
            {"the_page_says_how_much_of_the_log_is_read", t_the_page_says_how_much_of_the_log_is_read},
            {"the_card_says_it_after_a_close", t_the_card_says_it_after_a_close},
            {"a_run_that_is_always_ahead_is_not_called_reading", t_a_run_that_is_always_ahead_is_not_called_reading},
            {"a_log_that_starts_again_is_read_again", t_a_log_that_starts_again_is_read_again},
            {"only_a_working_card_is_said_to_wait", t_only_a_working_card_is_said_to_wait},
            {"a_refused_stop_stands_on_the_page", t_a_refused_stop_stands_on_the_page})
