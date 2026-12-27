#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"
#include "systems/factory_work/run/run_screen/tests/room_kit.h"

enum { LOG_SHARE = 2048, LABEL_REPAIR = 6, OLDER_RUN = 5, OLDEST_RUN = 9, NO_WAY_OUT = 69 };

enum { SAID_MESSAGES = 4, SAID_STATES_MOST = RUN_SAID_WHOLE * SAID_MESSAGES + SAID_MESSAGES - 1, FULLEST_SAID = 22 };

enum { JUI_LOG_LINES_KEPT = 256, JUI_LOG_BYTES_KEPT = 8192 };

_Static_assert(RUN_SHOW_ROWS_MAX <= JUI_LOG_LINES_KEPT && RUN_SHOW_TEXT_MAX <= JUI_LOG_BYTES_KEPT, "the log never drops a line of a part");

static const char log_own_words[] = "Jump to end";

static void leaves_room_for_the_log(ctest_t *test) {
    CHECK(test, room_kit_words(ROOM_KIT_ALL) + LOG_SHARE <= ROOM_KIT_FRAME_BYTES);
}

static bool page_has_room(uint8_t page) {
    return room_kit_words(page) + strlen(log_own_words) <= ROOM_KIT_FRAME_BYTES - ROOM_KIT_LOG_MOST;
}

static bool rows_have_room(void) {
    return page_has_room(ROOM_KIT_ALL);
}

static void t_a_patch_page_leaves_room_for_its_rows(ctest_t *test) {
    static const char *const letters[] = {"W", "\"", "\\", "\xC3\x84", "\xE2\x82\xAC", "\xF0\x9F\x8E\xB5"};
    run_ledger_row *row = room_kit_fullest_patch();
    for (uint32_t state = 0; state <= SAID_STATES_MOST; state++) {
        row->said = room_kit_said_at_most(state);
        CHECK(test, rows_have_room());
    }
    row->said = room_kit_said_at_most(FULLEST_SAID);
    for (size_t index = 0; index < sizeof letters / sizeof letters[0]; index++) {
        room_kit_title(row, letters[index]);
        CHECK(test, rows_have_room());
    }
}

static void t_every_end_of_a_run_leaves_that_room(ctest_t *test) {
    run_ledger_row *row = room_kit_fullest_patch();
    for (uint8_t phase = RUN_PHASE_PREPARING; phase <= RUN_PHASE_DISCARDED; phase++) {
        for (uint8_t outcome = 0; outcome <= RUN_AGENT_CRASHED; outcome++) {
            for (uint8_t cause = 0; cause <= RUN_AGENT_CAUSE_NO_ANSWER; cause++) {
                row->phase = phase;
                row->outcome = outcome;
                row->cause = cause;
                CHECK(test, rows_have_room());
            }
        }
    }
}

static void never_started(run_ledger_row *row) {
    row->cause = RUN_AGENT_CAUSE_EXIT;
    row->outcome = RUN_AGENT_FAILED;
    row->refused = 0;
    row->parent = UINT64_MAX;
    row->tries = 1;
    row->patch_bytes = 1;
    row->patch[0] = 1;
    row->exit_code = NO_WAY_OUT;
}

static void t_a_follow_up_that_never_started_leaves_that_room(ctest_t *test) {
    never_started(room_kit_fullest(RUN_PHASE_READY, RUN_STAGE_RUN, RUN_WHY_CONTENT));
    leaves_room_for_the_log(test);
    CHECK(test, look_kit_emits() && look_kit_has("its way out does not answer") && look_kit_has("with a note; Retry starts"));
    never_started(room_kit_fullest_patch());
    CHECK(test, rows_have_room() && look_kit_emits() && look_kit_has("with a note; Retry starts"));
}

static void t_every_refusal_leaves_that_room(ctest_t *test) {
    run_ledger_row *row = room_kit_fullest_patch();
    for (uint8_t reason = 0; reason <= RUN_WHY_UNCHECKED; reason++) {
        row->refused = reason;
        CHECK(test, rows_have_room());
    }
}

static void t_every_failed_publish_leaves_that_room(ctest_t *test) {
    run_ledger_row *row = room_kit_fullest_patch();
    for (uint8_t reason = 0; reason <= RUN_WHY_UNCHECKED; reason++) {
        row->reason = reason;
        CHECK(test, rows_have_room());
    }
}

static bool can_come(uint8_t verb, uint8_t answer) {
    bool starts = verb == RUN_VERB_START || verb == RUN_VERB_RETRY;
    return starts || (answer != RUN_ANSWER_BAD_ISSUE && answer != RUN_ANSWER_BAD_LIMIT);
}

static void t_every_answer_leaves_that_room(ctest_t *test) {
    static const uint32_t opened[] = {0, ROOM_KIT_PARTS - 1u};
    (void)room_kit_fullest_patch();
    for (uint8_t verb = RUN_VERB_START; verb < RUN_VERB_ISSUES; verb++) {
        for (uint8_t answer = 0; answer <= RUN_ANSWER_GONE; answer++) {
            for (size_t index = 0; index < sizeof opened / sizeof opened[0]; index++) {
                look_kit_view.verb = verb;
                look_kit_view.answer = answer;
                look_kit_view.patch.read.parts = opened[index];
                CHECK(test, !can_come(verb, answer) || rows_have_room());
            }
        }
    }
}

static void t_the_field_with_a_full_note_leaves_that_room(ctest_t *test) {
    static const uint8_t tries[] = {0, RUN_TRIES_MAX};
    run_ledger_row *row = room_kit_fullest_patch();
    look_kit_view.verb = RUN_VERB_RETRY;
    look_kit_view.again = RUN_SCREEN_AGAIN_ANSWERED;
    look_kit_view.again_run = look_kit_view.patch.run_id;
    for (uint8_t answer = 0; answer <= RUN_ANSWER_GONE; answer++) {
        look_kit_view.answer = answer;
        for (size_t index = 0; index < sizeof tries; index++) {
            row->tries = tries[index];
            CHECK(test, page_has_room(ROOM_KIT_NOTE) && rows_have_room());
        }
    }
}

static bool every_phase_has_room(run_ledger_row *row) {
    for (uint8_t phase = RUN_PHASE_PREPARING; phase <= RUN_PHASE_DISCARDED; phase++) {
        row->phase = phase;
        if (!rows_have_room() || !page_has_room(ROOM_KIT_NOTE)) return false;
    }
    return true;
}

static void t_every_line_about_the_chain_leaves_that_room(ctest_t *test) {
    static run_ledger_row one;
    run_ledger_row *row = room_kit_fullest_patch();
    row->parent = INT64_MAX - OLDEST_RUN;
    CHECK(test, rows_have_room() && page_has_room(ROOM_KIT_NOTE));
    row->tries = RUN_TRIES_MAX;
    CHECK(test, rows_have_room() && page_has_room(ROOM_KIT_NOTE));
    row->run_id = INT64_MAX - OLDER_RUN;
    look_kit_view.patch.run_id = row->run_id;
    one = *row;
    one.run_id = INT64_MAX;
    one.parent = row->run_id;
    row[1] = one;
    look_kit_ledger.used = 2;
    CHECK(test, every_phase_has_room(&row[1]));
    row[1].phase = RUN_PHASE_READY;
    one.run_id = UINT64_MAX;
    one.parent = row[1].run_id;
    row[2] = one;
    look_kit_ledger.used = 3;
    CHECK(test, every_phase_has_room(&row[2]));
}

static void t_the_fullest_screen_leaves_room_for_the_log(ctest_t *test) {
    room_kit_pull(room_kit_fullest(RUN_PHASE_FAILED, RUN_STAGE_HARVEST, RUN_PATCH_WHY_UNCHECKED));
    leaves_room_for_the_log(test);
    room_kit_pull(room_kit_fullest(RUN_PHASE_FAILED, RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET));
    leaves_room_for_the_log(test);
    room_kit_pull(room_kit_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT));
    leaves_room_for_the_log(test);
    room_kit_pull(room_kit_fullest(RUN_PHASE_PUBLISHED, RUN_STAGE_NONE, 0));
    leaves_room_for_the_log(test);
}

static void t_earlier_runs_leave_room_too(ctest_t *test) {
    static run_ledger_row one;
    one = *room_kit_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = INT64_MAX - RUN_LEDGER_ROWS + index;
    }
    look_kit_view.run_id = look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].run_id;
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    room_kit_pull(&look_kit_ledger.rows[RUN_LEDGER_ROWS - 1]);
    leaves_room_for_the_log(test);
}

static void t_earlier_runs_that_failed_leave_room_too(ctest_t *test) {
    static run_ledger_row one;
    one = *room_kit_fullest(RUN_PHASE_FAILED, RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = INT64_MAX - RUN_LEDGER_ROWS + index;
    }
    look_kit_view.run_id = look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].run_id;
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    leaves_room_for_the_log(test);
}

static void t_a_second_working_run_leaves_room_too(ctest_t *test) {
    static run_ledger_row one;
    one = *room_kit_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = INT64_MAX - RUN_LEDGER_ROWS + index;
    }
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    look_kit_ledger.limit = RUN_RUNS_MAX;
    look_kit_ledger.rows[0].phase = RUN_PHASE_HARVESTING;
    look_kit_view.run_id = look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].run_id;
    room_kit_pull(&look_kit_ledger.rows[RUN_LEDGER_ROWS - 1]);
    leaves_room_for_the_log(test);
    look_kit_ledger.rows[0].phase = RUN_PHASE_RUNNING;
    leaves_room_for_the_log(test);
    look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].phase = RUN_PHASE_RUNNING;
    leaves_room_for_the_log(test);
}

static void open_beside(uint8_t card, uint8_t beside) {
    static run_ledger_row one;
    run_ledger_row *older = &look_kit_ledger.rows[0];
    run_ledger_row *newest = &look_kit_ledger.rows[RUN_LEDGER_ROWS - 1];
    one = card == RUN_PHASE_FAILED ? *room_kit_fullest(card, RUN_STAGE_HARVEST, RUN_PATCH_WHY_UNCHECKED)
                                   : *room_kit_fullest(card, card == RUN_PHASE_PUBLISHED ? RUN_STAGE_NONE : RUN_STAGE_PUBLISH,
                                                   card == RUN_PHASE_PUBLISHED ? 0 : RUN_WHY_CONTENT);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = UINT64_MAX - RUN_LEDGER_ROWS + index;
        look_kit_ledger.rows[index].phase = RUN_PHASE_READY;
    }
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    look_kit_ledger.limit = RUN_RUNS_MAX;
    newest->phase = card;
    older->phase = beside;
    older->beside = 1;
    if (beside == RUN_PHASE_HARVESTING) {
        older->stage = RUN_STAGE_HARVEST;
        older->reason = RUN_PATCH_WHY_CONTAINER;
    }
    look_kit_view.run_id = newest->run_id;
    if (card == RUN_PHASE_PUBLISHED) room_kit_pull(newest);
}

static size_t words_with_a_refused_start(void) {
    size_t quiet = room_kit_words(ROOM_KIT_ALL);
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    look_kit_view.refused_issue = look_kit_ledger.rows[0].issue;
    size_t refused = room_kit_words(ROOM_KIT_ALL);
    return refused > quiet ? refused : quiet;
}

static size_t most_beside(uint8_t card) {
    static const uint8_t besides[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING};
    size_t most = 0;
    for (size_t index = 0; index < sizeof besides; index++) {
        open_beside(card, besides[index]);
        size_t words = words_with_a_refused_start();
        most = words > most ? words : most;
    }
    return most;
}

static void t_every_card_beside_a_working_run_leaves_room(ctest_t *test) {
    for (uint8_t card = RUN_PHASE_PREPARING; card <= RUN_PHASE_DISCARDED; card++) {
        CHECK(test, most_beside(card) + LOG_SHARE + LABEL_REPAIR <= ROOM_KIT_FRAME_BYTES);
    }
}

static size_t most_in_a_chain(uint8_t card) {
    size_t most = 0;
    for (uint8_t beside = RUN_PHASE_PREPARING; beside <= RUN_PHASE_DISCARDED; beside++) {
        open_beside(card, beside);
        for (uint32_t index = 1; index < RUN_LEDGER_ROWS; index++) {
            look_kit_ledger.rows[index].parent = look_kit_ledger.rows[index - 1u].run_id;
        }
        size_t words = words_with_a_refused_start();
        most = words > most ? words : most;
    }
    return most;
}

static void t_rows_that_name_a_later_run_leave_room(ctest_t *test) {
    size_t most = 0;
    for (uint8_t card = RUN_PHASE_PREPARING; card <= RUN_PHASE_DISCARDED; card++) {
        size_t words = most_in_a_chain(card);
        most = words > most ? words : most;
        CHECK(test, words + LOG_SHARE + LABEL_REPAIR <= ROOM_KIT_FRAME_BYTES);
    }
    printf("run_room: rows that name a later run take %zu bytes with the log, of %u\n", most + LOG_SHARE + LABEL_REPAIR,
           (unsigned)ROOM_KIT_FRAME_BYTES);
    CHECK(test, look_kit_emits() && look_kit_has(" went on from this one"));
}

static bool ended_has_room(uint8_t card, uint8_t outcome, uint8_t cause) {
    open_beside(card, RUN_PHASE_READY);
    look_kit_ledger.rows[0].outcome = outcome;
    look_kit_ledger.rows[0].cause = cause;
    return room_kit_words(ROOM_KIT_ALL) + LOG_SHARE + LABEL_REPAIR <= ROOM_KIT_FRAME_BYTES && look_kit_emits() &&
           look_kit_has("\"other\":[{\"id\":\"18446744073709551");
}

static void t_a_card_below_an_ended_run_leaves_room(ctest_t *test) {
    for (uint8_t card = RUN_PHASE_PREPARING; card <= RUN_PHASE_DISCARDED; card++) {
        for (uint8_t outcome = 0; outcome <= RUN_AGENT_CRASHED; outcome++) {
            for (uint8_t cause = 0; cause <= RUN_AGENT_CAUSE_NO_ANSWER; cause++) CHECK(test, ended_has_room(card, outcome, cause));
        }
    }
}

static bool log_page_has_room(uint8_t phase, uint8_t stage) {
    open_beside(RUN_PHASE_RUNNING, phase);
    look_kit_ledger.rows[0].stage = stage;
    look_kit_view.patch = (run_screen_patch){.run_id = look_kit_ledger.rows[0].run_id, .what = RUN_SHOW_LOG, .open = 1};
    look_kit_view.verb = RUN_VERB_STOP;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    look_kit_view.refused_run = look_kit_ledger.rows[0].run_id;
    return room_kit_words(ROOM_KIT_ALL) + LOG_SHARE + LABEL_REPAIR <= ROOM_KIT_FRAME_BYTES && look_kit_emits() &&
           look_kit_has(".\",\"note\":\"") && look_kit_has(" is not followed while this page is open.\",\"back\"");
}

static void t_the_log_page_of_an_older_run_leaves_that_room(ctest_t *test) {
    for (uint8_t phase = RUN_PHASE_PREPARING; phase <= RUN_PHASE_DISCARDED; phase++) {
        for (uint8_t stage = 0; stage <= RUN_STAGE_DISCARD; stage++) CHECK(test, log_page_has_room(phase, stage));
    }
}

static bool is_bound_well(core_str_t json, const char *mark, const char *text_key, const char *number_key) {
    core_str_t start = core_str_from_cstr(mark);
    for (size_t place = core_str_find(json, start); place != CORE_NPOS; place = core_str_find(json, start)) {
        json = (core_str_t){json.ptr + place + start.len, json.len - place - start.len};
        bool whole = core_str_starts_with(json, core_str_from_cstr("/"));
        bool number = number_key != NULL && core_str_starts_with(json, core_str_from_cstr(number_key));
        if (!whole && !number && !core_str_starts_with(json, core_str_from_cstr(text_key))) return false;
    }
    return true;
}

static size_t check_bound(ctest_t *test, const a2ui_view_comp_t *comp) {
    size_t said = 0;
    for (size_t each = 0; each < comp->prop_count; each++) {
        const a2ui_view_prop_t *prop = &room_kit_surface()->mem.props[comp->prop_start + each];
        if (!room_kit_said(prop->key)) continue;
        CHECK(test, is_bound_well(prop->json, "\"@path\":\"", "t\"", NULL));
        CHECK(test, is_bound_well(prop->json, "${", "t}", "id}"));
        if (core_str_find(prop->json, core_str_from_cstr("{\"@path\":\"t\"}")) != CORE_NPOS) said++;
    }
    return said;
}

static void t_a_row_says_only_what_is_counted(ctest_t *test) {
    size_t said = 0;
    (void)room_kit_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    CHECK(test, room_kit_draw());
    for (size_t index = 0; index < room_kit_surface()->comp_count; index++) {
        const a2ui_view_comp_t *comp = &room_kit_surface()->mem.comps[index];
        if (!core_str_starts_with(comp->comp_id, core_str_from_cstr("disk_"))) said += check_bound(test, comp);
    }
    CHECK(test, said > 0u);
}

static void t_two_projects_with_long_names_leave_room(ctest_t *test) {
    look_kit_two_projects(PROJECT_REPOSITORY_MOST);
    t_the_fullest_screen_leaves_room_for_the_log(test);
    t_earlier_runs_leave_room_too(test);
    t_earlier_runs_that_failed_leave_room_too(test);
    t_a_second_working_run_leaves_room_too(test);
    t_every_card_beside_a_working_run_leaves_room(test);
    look_kit_two_projects(0);
}

static void t_pages_of_two_projects_with_long_names_leave_room(ctest_t *test) {
    look_kit_two_projects(PROJECT_REPOSITORY_MOST);
    t_a_patch_page_leaves_room_for_its_rows(test);
    t_the_log_page_of_an_older_run_leaves_that_room(test);
    CHECK(test, look_kit_has(" of project 2 (WWWW") && look_kit_has("WWWW...)"));
    look_kit_two_projects(0);
}

static void t_chains_of_two_projects_with_long_names_leave_room(ctest_t *test) {
    look_kit_two_projects(PROJECT_REPOSITORY_MOST);
    t_rows_that_name_a_later_run_leave_room(test);
    look_kit_two_projects(0);
}

CTEST_SUITE("run_room",
            {"two_projects_with_long_names_leave_room", t_two_projects_with_long_names_leave_room},
            {"pages_of_two_projects_with_long_names_leave_room", t_pages_of_two_projects_with_long_names_leave_room},
            {"chains_of_two_projects_with_long_names_leave_room", t_chains_of_two_projects_with_long_names_leave_room},
            {"a_follow_up_that_never_started_leaves_that_room", t_a_follow_up_that_never_started_leaves_that_room},
            {"a_row_says_only_what_is_counted", t_a_row_says_only_what_is_counted},
            {"a_patch_page_leaves_room_for_its_rows", t_a_patch_page_leaves_room_for_its_rows},
            {"the_field_with_a_full_note_leaves_that_room", t_the_field_with_a_full_note_leaves_that_room},
            {"every_line_about_the_chain_leaves_that_room", t_every_line_about_the_chain_leaves_that_room},
            {"the_log_page_of_an_older_run_leaves_that_room", t_the_log_page_of_an_older_run_leaves_that_room},
            {"every_answer_leaves_that_room", t_every_answer_leaves_that_room},
            {"every_end_of_a_run_leaves_that_room", t_every_end_of_a_run_leaves_that_room},
            {"every_refusal_leaves_that_room", t_every_refusal_leaves_that_room},
            {"every_failed_publish_leaves_that_room", t_every_failed_publish_leaves_that_room},
            {"earlier_runs_leave_room_too", t_earlier_runs_leave_room_too},
            {"earlier_runs_that_failed_leave_room_too", t_earlier_runs_that_failed_leave_room_too},
            {"a_second_working_run_leaves_room_too", t_a_second_working_run_leaves_room_too},
            {"the_fullest_screen_leaves_room_for_the_log", t_the_fullest_screen_leaves_room_for_the_log},
            {"a_card_below_an_ended_run_leaves_room", t_a_card_below_an_ended_run_leaves_room},
            {"rows_that_name_a_later_run_leave_room", t_rows_that_name_a_later_run_leave_room},
            {"every_card_beside_a_working_run_leaves_room", t_every_card_beside_a_working_run_leaves_room})
