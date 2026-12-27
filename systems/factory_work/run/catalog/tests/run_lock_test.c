#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/catalog/run_lock.h"

static void t_factory_run_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&factory_run_catalog, &report), EVCAT_OK);
}

static void t_factory_run_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&factory_run_catalog, factory_run_lock, factory_run_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_the_entries_keep_their_kinds(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, factory_run_catalog.entry_count, 85u);
    CHECK(test, factory_run_catalog.entries[RUN_BRIEF_TITLED - base] == &run_brief_titled_entry);
    CHECK_EQ_U64(test, RUN_SCREEN_PRESSED, 12309u);
    CHECK(test, factory_run_catalog.entries[RUN_SCREEN_PRESSED - base] == &run_screen_pressed_entry);
    CHECK_EQ_STR(test, factory_run_catalog.entries[RUN_IO_BLOB_STORED - base]->name, "io.blob_stored");
    CHECK(test, factory_run_catalog.entries[RUN_CONTAINER_WANTED - base] == &run_container_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CONTAINER_STOP - base] == &run_container_stop_entry);
    CHECK(test, factory_run_catalog.entries[RUN_WANTED - base] == &run_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_LOST - base] == &run_lost_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PROC_START_WANTED - base] == &proc_start_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PROC_START_REFUSED - base] == &proc_start_refused_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CLOCK_WAKE - base] == &clock_wake_entry);
    CHECK_EQ_U64(test, run_wanted_entry.tail_max_bytes, PROC_START_TAIL_MAX);
    CHECK_EQ_U64(test, 32u + RUN_WANTED_BYTES + run_wanted_entry.tail_max_bytes, 65520u);
}

static void t_the_limit_entry_keeps_its_kind(ctest_t *test) {
    CHECK(test, factory_run_catalog.entries[RUN_LIMIT - RUN_SCOPE * EV_SCOPE_KINDS] == &run_limit_entry);
}

static void t_the_output_entries_keep_their_kinds(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK(test, factory_run_catalog.entries[RUN_OUTPUT_WANTED - base] == &run_output_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_OUTPUT_WINDOW - base] == &run_output_window_entry);
    CHECK(test, factory_run_catalog.entries[RUN_OUTPUT_INDEXED - base] == &run_output_indexed_entry);
    CHECK(test, factory_run_catalog.entries[RUN_OUTPUT_DROPPED - base] == &run_output_dropped_entry);
    CHECK(test, factory_run_catalog.entries[RUN_OUTPUT_READ - base] == &run_output_read_entry);
    CHECK_EQ_U64(test, 32u + RUN_OUTPUT_WINDOW_BYTES + run_output_window_entry.tail_max_bytes, 49424u);
}

static evcat_validity pressed_values(uint8_t button, uint8_t reserved) {
    unsigned char room[RUN_SCREEN_PRESSED_BYTES];
    run_screen_pressed pressed = {.conn = 5u, .button = button};
    pressed.reserved[RUN_SCREEN_PRESSED_RESERVED - 1] = reserved;
    memcpy(room, &pressed, sizeof pressed);
    if (reserved != 0u) return evcat_layout(&run_screen_pressed_entry, room, sizeof room);
    return evcat_values(&run_screen_pressed_entry, room, sizeof room);
}

static void t_screen_pressed_values_hold(ctest_t *test) {
    CHECK_EQ_I64(test, pressed_values(RUN_BUTTON_START, 0u), EVCAT_VALID);
    CHECK_EQ_I64(test, pressed_values(RUN_BUTTON_STOP, 0u), EVCAT_VALID);
    CHECK_EQ_I64(test, pressed_values(0u, 0u), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pressed_values(3u, 0u), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, pressed_values(RUN_BUTTON_START, 1u), EVCAT_NOT_ZERO);
}

static void t_the_clone_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_CLONE_WANTED, 12311u);
    CHECK_EQ_U64(test, RUN_CLONE_FAILED, 12314u);
    CHECK(test, factory_run_catalog.entries[RUN_CLONE_WANTED - base] == &run_clone_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CLONE_BASED - base] == &run_clone_based_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CLONE_SIZED - base] == &run_clone_sized_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CLONE_FAILED - base] == &run_clone_failed_entry);
}

static evcat_validity clone_values(const ev_entry *entry, const void *event, uint32_t len) {
    unsigned char room[RUN_CLONE_WANTED_BYTES];
    memcpy(room, event, len);
    return evcat_values(entry, room, len);
}

static void t_clone_values_hold(ctest_t *test) {
    run_clone_wanted want = {.run_id = 7u, .wall_limit_ms = 1u};
    run_clone_failed failed = {.run_id = 7u, .step = RUN_CLONE_STEP_HIGH, .reason = RUN_CLONE_WHY_PIECES};
    CHECK_EQ_I64(test, clone_values(&run_clone_wanted_entry, &want, sizeof want), EVCAT_VALID);
    want.wall_limit_ms = 0u;
    CHECK_EQ_I64(test, clone_values(&run_clone_wanted_entry, &want, sizeof want), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, clone_values(&run_clone_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.reason = 0u;
    CHECK_EQ_I64(test, clone_values(&run_clone_failed_entry, &failed, sizeof failed), EVCAT_OUT_OF_RANGE);
    failed.reason = RUN_CLONE_WHY_PIECES + 1u;
    CHECK_EQ_I64(test, clone_values(&run_clone_failed_entry, &failed, sizeof failed), EVCAT_OUT_OF_RANGE);
    failed.reason = RUN_CLONE_WHY_BAD;
    failed.step = RUN_CLONE_STEP_HIGH + 1u;
    CHECK_EQ_I64(test, clone_values(&run_clone_failed_entry, &failed, sizeof failed), EVCAT_OUT_OF_RANGE);
}

static void t_the_agent_entries_follow(ctest_t *test) {
    uint32_t base = (uint32_t)RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_AGENT_READ, 12315u);
    CHECK_EQ_U64(test, RUN_AGENT_ENDED, 12319u);
    CHECK(test, factory_run_catalog.entries[RUN_AGENT_READ - base] == &run_agent_read_entry);
    CHECK(test, factory_run_catalog.entries[RUN_AGENT_STEP - base] == &run_agent_step_entry);
    CHECK(test, factory_run_catalog.entries[RUN_AGENT_TOOL - base] == &run_agent_tool_entry);
    CHECK(test, factory_run_catalog.entries[RUN_AGENT_USAGE - base] == &run_agent_usage_entry);
    CHECK(test, factory_run_catalog.entries[RUN_AGENT_ENDED - base] == &run_agent_ended_entry);
    CHECK_EQ_U64(test, run_agent_read_entry.tail_max_bytes, 224u);
}

static evcat_validity agent_values(const ev_entry *entry, const void *event, uint32_t len) {
    unsigned char room[RUN_AGENT_ENDED_BYTES];
    memcpy(room, event, len);
    return evcat_values(entry, room, len);
}

static void t_agent_values_hold(ctest_t *test) {
    run_agent_tool tool = {.run_id = 7u, .state = RUN_AGENT_LAST_STATE};
    run_agent_ended ended = {.run_id = 7u, .outcome = RUN_AGENT_CRASHED, .cause = RUN_AGENT_CAUSE_NO_ANSWER};
    CHECK_EQ_I64(test, agent_values(&run_agent_tool_entry, &tool, sizeof tool), EVCAT_VALID);
    tool.state = RUN_AGENT_LAST_STATE + 1u;
    CHECK_EQ_I64(test, agent_values(&run_agent_tool_entry, &tool, sizeof tool), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_agent_ended_entry, &ended, sizeof ended), EVCAT_VALID);
    ended.outcome = 0u;
    CHECK_EQ_I64(test, agent_values(&run_agent_ended_entry, &ended, sizeof ended), EVCAT_OUT_OF_RANGE);
    ended.outcome = RUN_AGENT_CRASHED + 1u;
    CHECK_EQ_I64(test, agent_values(&run_agent_ended_entry, &ended, sizeof ended), EVCAT_OUT_OF_RANGE);
    ended.outcome = RUN_AGENT_SUCCESS;
    ended.cause = RUN_AGENT_CAUSE_NO_ANSWER + 1u;
    CHECK_EQ_I64(test, agent_values(&run_agent_ended_entry, &ended, sizeof ended), EVCAT_OUT_OF_RANGE);
    ended.cause = RUN_AGENT_CAUSE_NONE;
    ended.tally.first_error = RUN_AGENT_LAST_ERROR + 1u;
    CHECK_EQ_I64(test, agent_values(&run_agent_ended_entry, &ended, sizeof ended), EVCAT_OUT_OF_RANGE);
}

static void t_the_brief_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_BRIEF_WANTED, 12320u);
    CHECK_EQ_U64(test, RUN_IO_BLOB_CLOSE, 12326u);
    CHECK(test, factory_run_catalog.entries[RUN_BRIEF_WANTED - base] == &run_brief_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_BRIEF_BASED - base] == &run_brief_based_entry);
    CHECK(test, factory_run_catalog.entries[RUN_BRIEF_COMPOSE - base] == &run_brief_compose_entry);
    CHECK(test, factory_run_catalog.entries[RUN_BRIEF_READY - base] == &run_brief_ready_entry);
    CHECK(test, factory_run_catalog.entries[RUN_BRIEF_FAILED - base] == &run_brief_failed_entry);
    CHECK(test, factory_run_catalog.entries[RUN_IO_BLOB_PART - base] == &io_blob_part_entry);
    CHECK(test, factory_run_catalog.entries[RUN_IO_BLOB_CLOSE - base] == &io_blob_close_entry);
    CHECK(test, run_brief_compose_entry.border == EV_INTERNAL);
    CHECK(test, run_brief_ready_entry.border == EV_EXTERNAL);
    CHECK_EQ_U64(test, io_blob_part_entry.tail_max_bytes, IO_BLOB_PART_MAX);
}

static void t_brief_values_hold(ctest_t *test) {
    run_brief_wanted want = {.run_id = 7u, .wall_limit_ms = 1u, .issue = 1u};
    run_brief_failed failed = {.run_id = 7u, .step = RUN_BRIEF_LAST_STEP, .reason = RUN_BRIEF_WHY_STOPPED};
    run_brief_ready ready = {.run_id = 7u, .bytes = RUN_BRIEF_TEXT_MAX, .issue = 1u};
    CHECK_EQ_I64(test, agent_values(&run_brief_wanted_entry, &want, sizeof want), EVCAT_VALID);
    want.issue = 0u;
    CHECK_EQ_I64(test, agent_values(&run_brief_wanted_entry, &want, sizeof want), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.reason = RUN_BRIEF_WHY_OUTSIDER;
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.reason = RUN_BRIEF_WHY_PULL;
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.reason = RUN_BRIEF_WHY_SECRET;
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.reason = RUN_BRIEF_WHY_UNCHECKED;
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.reason = RUN_BRIEF_WHY_UNCHECKED + 1u;
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_OUT_OF_RANGE);
    failed.reason = RUN_BRIEF_WHY_BAD;
    failed.step = RUN_BRIEF_LAST_STEP + 1u;
    CHECK_EQ_I64(test, agent_values(&run_brief_failed_entry, &failed, sizeof failed), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_brief_ready_entry, &ready, sizeof ready), EVCAT_VALID);
    ready.bytes = RUN_BRIEF_TEXT_MAX + 1u;
    CHECK_EQ_I64(test, agent_values(&run_brief_ready_entry, &ready, sizeof ready), EVCAT_OUT_OF_RANGE);
}

static void t_the_order_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_ASKED, 12327u);
    CHECK(test, factory_run_catalog.entries[RUN_ASKED - base] == &run_asked_entry);
    CHECK(test, factory_run_catalog.entries[RUN_ANSWERED - base] == &run_answered_entry);
    CHECK(test, factory_run_catalog.entries[RUN_DISCARD_WANTED - base] == &run_discard_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_DISCARDED - base] == &run_discarded_entry);
    CHECK(test, factory_run_catalog.entries[RUN_ISSUES_WANTED - base] == &run_issues_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_ISSUES_LISTED - base] == &run_issues_listed_entry);
    CHECK(test, factory_run_catalog.entries[RUN_ISSUES_FAILED - base] == &run_issues_failed_entry);
}

static void t_the_limit_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK(test, factory_run_catalog.entries[RUN_START_ASKED - base] == &run_start_asked_entry);
    CHECK(test, factory_run_catalog.entries[RUN_LIMITS_SET - base] == &run_limits_set_entry);
    CHECK(test, factory_run_catalog.entries[RUN_LIMITS_REACHED - base] == &run_limits_reached_entry);
}

static void t_the_tool_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK(test, factory_run_catalog.entries[RUN_CALL_ASKED - base] == &call_asked_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CALL_REPLY - base] == &call_reply_entry);
    CHECK(test, factory_run_catalog.entries[RUN_DECLARE_ROW - base] == &declare_row_entry);
    CHECK_EQ_U64(test, RUN_DECLARE_ROW, 12342u);
}

static void t_the_result_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_PATCH_READY, 12329u);
    CHECK_EQ_U64(test, RUN_PULL_SEEN, 12334u);
    CHECK(test, factory_run_catalog.entries[RUN_PATCH_READY - base] == &run_patch_ready_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PATCH_FAILED - base] == &run_patch_failed_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PUBLISH_WANTED - base] == &run_publish_wanted_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PUBLISHED - base] == &run_published_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PUBLISH_FAILED - base] == &run_publish_failed_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PULL_SEEN - base] == &run_pull_seen_entry);
}

static void t_the_inner_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_PATCH_CHECK, 12343u);
    CHECK_EQ_U64(test, RUN_PUBLISH_FOUND, 12344u);
    CHECK(test, factory_run_catalog.entries[RUN_PATCH_CHECK - base] == &run_patch_check_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PUBLISH_FOUND - base] == &run_publish_found_entry);
    CHECK_EQ_U64(test, run_patch_check_entry.fixed_bytes, 80u);
    CHECK_EQ_U64(test, run_publish_found_entry.fixed_bytes, 56u);
    CHECK(test, run_patch_check_entry.border == EV_INTERNAL);
    CHECK(test, run_publish_found_entry.border == EV_INTERNAL);
}

static void t_the_mvp_sizes_hold(ctest_t *test) {
    static const uint32_t bytes[] = {32u, 24u, 96u, 16u, 128u, 56u, 16u, 24u, 8u, 16u, 8u, 8u, 8u, 32u, 16u, 48u};
    const uint32_t first = RUN_ASKED - RUN_SCOPE * EV_SCOPE_KINDS;
    for (uint32_t index = 0; index < sizeof bytes / sizeof bytes[0]; index++) {
        CHECK_EQ_U64(test, factory_run_catalog.entries[first + index]->fixed_bytes, bytes[index]);
        CHECK(test, factory_run_catalog.entries[first + index]->border == EV_EXTERNAL);
    }
    CHECK_EQ_U64(test, run_patch_ready_entry.tail_max_bytes, 8192u);
    CHECK_EQ_U64(test, run_publish_wanted_entry.tail_max_bytes, 200u);
    CHECK_EQ_U64(test, run_issues_listed_entry.tail_max_bytes, 8192u);
}

static void t_order_values_hold(ctest_t *test) {
    run_asked asked = {.wall_limit_ms = RUN_ASKED_WALL_MAX_MS, .verb = RUN_VERB_ISSUES, .source = RUN_SOURCE_TOOL};
    run_answered answered = {.verb = RUN_VERB_START, .source = RUN_SOURCE_SCREEN, .answer = RUN_ANSWER_GONE};
    run_discarded discarded = {.run_id = 7u, .reason = RUN_DISCARDED_DONE};
    CHECK_EQ_I64(test, agent_values(&run_asked_entry, &asked, sizeof asked), EVCAT_VALID);
    asked.wall_limit_ms = RUN_ASKED_WALL_MAX_MS + 1u;
    CHECK_EQ_I64(test, agent_values(&run_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    asked.wall_limit_ms = 0u;
    asked.verb = 0u;
    CHECK_EQ_I64(test, agent_values(&run_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_answered_entry, &answered, sizeof answered), EVCAT_VALID);
    answered.answer = RUN_ANSWER_GONE + 1u;
    CHECK_EQ_I64(test, agent_values(&run_answered_entry, &answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_discarded_entry, &discarded, sizeof discarded), EVCAT_VALID);
    discarded.reason = RUN_WHY_STORE + 1u;
    CHECK_EQ_I64(test, agent_values(&run_discarded_entry, &discarded, sizeof discarded), EVCAT_OUT_OF_RANGE);
}

static void t_place_values_hold(ctest_t *test) {
    run_place_set place = {.run_id = 7u, .place = RUN_PLACE_FIRST};
    CHECK(test, factory_run_catalog.entries[RUN_PLACE_SET - RUN_SCOPE * EV_SCOPE_KINDS] == &run_place_set_entry);
    CHECK_EQ_I64(test, agent_values(&run_place_set_entry, &place, sizeof place), EVCAT_VALID);
    place.place = RUN_PLACE_SECOND;
    CHECK_EQ_I64(test, agent_values(&run_place_set_entry, &place, sizeof place), EVCAT_VALID);
    place.place = RUN_PLACE_SECOND + 1u;
    CHECK_EQ_I64(test, agent_values(&run_place_set_entry, &place, sizeof place), EVCAT_OUT_OF_RANGE);
    place.place = 0u;
    CHECK_EQ_I64(test, agent_values(&run_place_set_entry, &place, sizeof place), EVCAT_OUT_OF_RANGE);
}

static void t_the_project_entries_follow(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, RUN_PROJECT_ASKED, 12365u);
    CHECK_EQ_U64(test, RUN_READ_OVER, 12367u);
    CHECK(test, factory_run_catalog.entries[RUN_PROJECT_ASKED - base] == &run_project_asked_entry);
    CHECK(test, factory_run_catalog.entries[RUN_PROJECT_SET - base] == &run_project_set_entry);
    CHECK(test, factory_run_catalog.entries[RUN_READ_OVER - base] == &run_read_over_entry);
}

static void t_the_lists_of_projects_follow(ctest_t *test) {
    run_project_issues read = {.step_id = 1u, .project = 2u, .state = RUN_LIST_READ};
    CHECK_EQ_U64(test, RUN_PROJECT_ISSUES, 12371u);
    CHECK(test, factory_run_catalog.entries[RUN_PROJECT_ISSUES - RUN_SCOPE * EV_SCOPE_KINDS] == &run_project_issues_entry);
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_VALID);
    read.state = 0u;
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
    read.state = RUN_LIST_FAILED + 1u;
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
    read = (run_project_issues){.step_id = 1u, .project = 2u, .state = RUN_LIST_FAILED, .reason = RUN_WHY_STORE};
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_VALID);
    read.reason = RUN_WHY_STORE + 1u;
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
    read = (run_project_issues){.step_id = 1u, .state = RUN_LIST_READ};
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
    read = (run_project_issues){.step_id = 1u, .project = 2u, .spare_long = 1u, .state = RUN_LIST_READ};
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
    read = (run_project_issues){.step_id = 1u, .project = 2u, .spare_number = 1u, .state = RUN_LIST_READ};
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
}

static void t_the_check_of_a_list_follows(ctest_t *test) {
    run_list_check check = {.step_id = 1u, .length = 1u};
    CHECK_EQ_U64(test, RUN_LIST_CHECK, 12372u);
    CHECK(test, factory_run_catalog.entries[RUN_LIST_CHECK - RUN_SCOPE * EV_SCOPE_KINDS] == &run_list_check_entry);
    CHECK(test, run_list_check_entry.border == EV_INTERNAL);
    CHECK_EQ_I64(test, agent_values(&run_list_check_entry, &check, sizeof check), EVCAT_VALID);
    check.spare_number = 1u;
    CHECK_EQ_I64(test, agent_values(&run_list_check_entry, &check, sizeof check), EVCAT_OUT_OF_RANGE);
    check = (run_list_check){.step_id = 1u, .length = RUN_LIST_CHECK_LENGTH_MAX + 1u};
    CHECK_EQ_I64(test, agent_values(&run_list_check_entry, &check, sizeof check), EVCAT_OUT_OF_RANGE);
    check.length = 0u;
    CHECK_EQ_I64(test, agent_values(&run_list_check_entry, &check, sizeof check), EVCAT_OUT_OF_RANGE);
    check = (run_list_check){.length = 1u};
    CHECK_EQ_I64(test, agent_values(&run_list_check_entry, &check, sizeof check), EVCAT_OUT_OF_RANGE);
}

static void t_a_question_and_an_answer_that_fits_follow(ctest_t *test) {
    run_list_asked asked = {.project = 2u};
    run_project_issues read = {.step_id = 1u, .project = 2u, .count = 2048u, .state = RUN_LIST_READ};
    CHECK_EQ_U64(test, RUN_LIST_ASKED, 12370u);
    CHECK(test, factory_run_catalog.entries[RUN_LIST_ASKED - RUN_SCOPE * EV_SCOPE_KINDS] == &run_list_asked_entry);
    CHECK_EQ_I64(test, agent_values(&run_list_asked_entry, &asked, sizeof asked), EVCAT_VALID);
    asked.spare_long = 1u;
    CHECK_EQ_I64(test, agent_values(&run_list_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    asked = (run_list_asked){.project = 2u, .spare_number = 1u};
    CHECK_EQ_I64(test, agent_values(&run_list_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    asked = (run_list_asked){.project = 0u};
    CHECK_EQ_I64(test, agent_values(&run_list_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_VALID);
    read.count++;
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
    read = (run_project_issues){.project = 2u, .state = RUN_LIST_READ};
    CHECK_EQ_I64(test, agent_values(&run_project_issues_entry, &read, sizeof read), EVCAT_OUT_OF_RANGE);
}

static void t_the_guarded_entry_follows(ctest_t *test) {
    run_patch_guarded guarded = {.run_id = 7u, .files = 2u};
    CHECK_EQ_U64(test, RUN_PATCH_GUARDED, 12368u);
    CHECK(test, factory_run_catalog.entries[RUN_PATCH_GUARDED - RUN_SCOPE * EV_SCOPE_KINDS] == &run_patch_guarded_entry);
    CHECK_EQ_I64(test, agent_values(&run_patch_guarded_entry, &guarded, sizeof guarded), EVCAT_VALID);
    CHECK_EQ_U64(test, RUN_GUARD_CHECK, 12369u);
    CHECK(test, factory_run_catalog.entries[RUN_GUARD_CHECK - RUN_SCOPE * EV_SCOPE_KINDS] == &run_guard_check_entry);
    CHECK(test, run_guard_check_entry.border == EV_INTERNAL);
    guarded.spare_count = 1u;
    CHECK_EQ_I64(test, agent_values(&run_patch_guarded_entry, &guarded, sizeof guarded), EVCAT_OUT_OF_RANGE);
}

static void t_project_values_hold(ctest_t *test) {
    run_project_asked asked = {.project = 1u, .source = RUN_SOURCE_TOOL, .role = RUN_ROLE_READING, .program = RUN_PROGRAM_MOST};
    run_project_set set = {.run_id = 7u, .project = UINT32_MAX, .role = RUN_ROLE_BUILDING, .program = RUN_PROGRAM_OF_SETTINGS};
    CHECK_EQ_I64(test, agent_values(&run_project_asked_entry, &asked, sizeof asked), EVCAT_VALID);
    asked.spare_long = 1u;
    CHECK_EQ_I64(test, agent_values(&run_project_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    asked.spare_long = 0u;
    asked.project = 0u;
    CHECK_EQ_I64(test, agent_values(&run_project_asked_entry, &asked, sizeof asked), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_project_set_entry, &set, sizeof set), EVCAT_VALID);
    set.starter = RUN_STARTER_ITEM + 1u;
    CHECK_EQ_I64(test, agent_values(&run_project_set_entry, &set, sizeof set), EVCAT_OUT_OF_RANGE);
}

static void t_read_over_values_hold(ctest_t *test) {
    unsigned char room[RUN_READ_OVER_BYTES];
    run_read_over over = {.run_id = 9u, .read_run = 7u, .project = 1u, .verdict = RUN_READ_YES, .commit_bytes = RUN_READ_COMMIT_SHORT,
                          .reader = RUN_READER_FIRST};
    memcpy(room, &over, sizeof over);
    CHECK_EQ_I64(test, evcat_values(&run_read_over_entry, room, sizeof room), EVCAT_VALID);
    over.verdict = 0u;
    memcpy(room, &over, sizeof over);
    CHECK_EQ_I64(test, evcat_values(&run_read_over_entry, room, sizeof room), EVCAT_OUT_OF_RANGE);
}

static void t_limit_values_hold(ctest_t *test) {
    run_start_asked start = {.wall_limit_ms = UINT32_MAX, .steps = UINT16_MAX, .given = RUN_GIVEN_ALL, .source = RUN_SOURCE_TOOL};
    run_limits_set limits = {.run_id = 7u, .wall_limit_ms = RUN_ASKED_WALL_MAX_MS, .steps = RUN_STEPS_MAX};
    run_limits_reached reached = {.run_id = 7u, .most = RUN_STEPS_DEFAULT, .limit = RUN_LIMIT_STEPS};
    CHECK_EQ_I64(test, agent_values(&run_start_asked_entry, &start, sizeof start), EVCAT_VALID);
    start.given = RUN_GIVEN_MOST;
    CHECK_EQ_I64(test, agent_values(&run_start_asked_entry, &start, sizeof start), EVCAT_VALID);
    start.given = RUN_GIVEN_MOST + 1u;
    CHECK_EQ_I64(test, agent_values(&run_start_asked_entry, &start, sizeof start), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_limits_set_entry, &limits, sizeof limits), EVCAT_VALID);
    limits.steps = RUN_STEPS_MAX + 1u;
    CHECK_EQ_I64(test, agent_values(&run_limits_set_entry, &limits, sizeof limits), EVCAT_OUT_OF_RANGE);
    limits.steps = 0u;
    CHECK_EQ_I64(test, agent_values(&run_limits_set_entry, &limits, sizeof limits), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_limits_reached_entry, &reached, sizeof reached), EVCAT_VALID);
    reached.limit = RUN_LIMIT_STEPS + 1u;
    CHECK_EQ_I64(test, agent_values(&run_limits_reached_entry, &reached, sizeof reached), EVCAT_OUT_OF_RANGE);
}

static void t_result_values_hold(ctest_t *test) {
    run_patch_ready ready = {.run_id = 7u, .verdict = RUN_PATCH_BAD_MODE, .has_report = 1u};
    run_publish_failed failed = {.run_id = 7u, .step = RUN_PUBLISH_LAST_STEP, .reason = RUN_WHY_BRANCH};
    run_pull_seen seen = {.run_id = 7u, .pull = 1u, .state = RUN_PULL_CLOSED};
    CHECK_EQ_I64(test, agent_values(&run_patch_ready_entry, &ready, sizeof ready), EVCAT_VALID);
    ready.verdict = RUN_PATCH_BAD_MODE + 1u;
    CHECK_EQ_I64(test, agent_values(&run_patch_ready_entry, &ready, sizeof ready), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_publish_failed_entry, &failed, sizeof failed), EVCAT_VALID);
    failed.step = RUN_PUBLISH_LAST_STEP + 1u;
    CHECK_EQ_I64(test, agent_values(&run_publish_failed_entry, &failed, sizeof failed), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, agent_values(&run_pull_seen_entry, &seen, sizeof seen), EVCAT_VALID);
    seen.state = 0u;
    CHECK_EQ_I64(test, agent_values(&run_pull_seen_entry, &seen, sizeof seen), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("factory_run_lock",
            {"factory_run_catalog_layout_holds", t_factory_run_catalog_layout_holds},
            {"factory_run_lock_matches_catalog", t_factory_run_lock_matches_catalog},
            {"the_entries_keep_their_kinds", t_the_entries_keep_their_kinds},
            {"the_limit_entry_keeps_its_kind", t_the_limit_entry_keeps_its_kind},
            {"the_output_entries_keep_their_kinds", t_the_output_entries_keep_their_kinds},
            {"screen_pressed_values_hold", t_screen_pressed_values_hold},
            {"the_clone_entries_follow", t_the_clone_entries_follow},
            {"clone_values_hold", t_clone_values_hold},
            {"the_agent_entries_follow", t_the_agent_entries_follow},
            {"agent_values_hold", t_agent_values_hold},
            {"the_brief_entries_follow", t_the_brief_entries_follow},
            {"brief_values_hold", t_brief_values_hold},
            {"the_order_entries_follow", t_the_order_entries_follow},
            {"the_limit_entries_follow", t_the_limit_entries_follow},
            {"the_tool_entries_follow", t_the_tool_entries_follow},
            {"the_result_entries_follow", t_the_result_entries_follow},
            {"the_inner_entries_follow", t_the_inner_entries_follow},
            {"the_mvp_sizes_hold", t_the_mvp_sizes_hold},
            {"order_values_hold", t_order_values_hold},
            {"limit_values_hold", t_limit_values_hold},
            {"place_values_hold", t_place_values_hold},
            {"the_project_entries_follow", t_the_project_entries_follow},
            {"the_guarded_entry_follows", t_the_guarded_entry_follows},
            {"the_lists_of_projects_follow", t_the_lists_of_projects_follow},
            {"a_question_and_an_answer_that_fits_follow", t_a_question_and_an_answer_that_fits_follow},
            {"the_check_of_a_list_follows", t_the_check_of_a_list_follows},
            {"project_values_hold", t_project_values_hold},
            {"read_over_values_hold", t_read_over_values_hold},
            {"result_values_hold", t_result_values_hold})
