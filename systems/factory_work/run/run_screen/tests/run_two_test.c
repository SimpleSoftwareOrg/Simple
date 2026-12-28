#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OLDER = 1000, MIDDLE = 1001, NEWEST = 1002, ENDED = 990, OTHER_ISSUE = 577, LAST_ISSUE = 578 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char text[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static a2ui_view_scratch_t scratch;

static bool draw(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, text};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    (void)a2ui_view_init(&surface, &caps, &mem);
    return run_screen_render(&request) == A2UI_VIEW_OK;
}

static char shown[RUN_SCREEN_WORDS_MAX * 2];

static const char *value_of(const char *path) {
    core_str_t found = core_str_from_cstr("none");
    for (size_t index = 0; index < surface.data_count; index++) {
        if (core_str_eq(surface.mem.data[index].path, core_str_from_cstr(path))) found = surface.mem.data[index].json;
    }
    size_t kept = found.len < sizeof shown ? found.len : sizeof shown - 1u;
    memcpy(shown, found.ptr, kept);
    shown[kept] = '\0';
    return shown;
}

static bool holds(const char *whole, const char *part) {
    return core_str_find(core_str_from_cstr(whole), core_str_from_cstr(part)) != CORE_NPOS;
}

static bool holds_str(core_str_t whole, const char *part) {
    return core_str_find(whole, core_str_from_cstr(part)) != CORE_NPOS;
}

static core_str_t children_of(const char *component) {
    for (size_t index = 0; index < surface.comp_count; index++) {
        const a2ui_view_comp_t *comp = &surface.mem.comps[index];
        if (!core_str_eq(comp->comp_id, core_str_from_cstr(component))) continue;
        for (size_t each = 0; each < comp->prop_count; each++) {
            const a2ui_view_prop_t *prop = &surface.mem.props[comp->prop_start + each];
            if (core_str_eq(prop->key, core_str_from_cstr("children"))) return prop->json;
        }
    }
    return core_str_from_cstr("none");
}

static core_str_t prop_of(const a2ui_view_comp_t *comp, const char *key) {
    for (size_t each = 0; each < comp->prop_count; each++) {
        const a2ui_view_prop_t *prop = &surface.mem.props[comp->prop_start + each];
        if (core_str_eq(prop->key, core_str_from_cstr(key))) return prop->json;
    }
    return core_str_from_cstr("");
}

static uint32_t presses_by_id(ctest_t *test) {
    uint32_t found = 0;
    for (size_t index = 0; index < surface.comp_count; index++) {
        const a2ui_view_comp_t *comp = &surface.mem.comps[index];
        core_str_t action = prop_of(comp, "action");
        if (!holds_str(action, "\"run\":") || core_str_starts_with(comp->comp_id, core_str_from_cstr("patch_"))) continue;
        CHECK(test, holds_str(action, "\"run\":{\"@path\":\"id\"}") || holds_str(action, "\"run\":{\"@path\":\"run\"}"));
        found++;
    }
    return found;
}

static run_ledger_row *add(uint64_t run_id, uint32_t issue, uint8_t phase) {
    run_ledger_row *row = &look_kit_ledger.rows[look_kit_ledger.used];
    run_ledger_set_beside(&look_kit_ledger);
    *row = (run_ledger_row){.run_id = run_id, .issue = issue, .phase = phase, .asked_us = LOOK_KIT_SECOND};
    look_kit_ledger.used++;
    look_kit_view.run_id = run_id;
    return row;
}

static void open_two(uint8_t older, uint8_t newest) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_ledger.limit = 2u;
    look_kit_view.now_us = LOOK_KIT_SECOND;
    (void)add(OLDER, LOOK_KIT_ISSUE, older);
    (void)add(MIDDLE, OTHER_ISSUE, newest);
}

static void refuse(uint8_t verb, uint8_t answer, uint64_t run_id, uint32_t issue) {
    ev_head head = {.time_us = LOOK_KIT_SECOND};
    run_answered event = {.run_id = run_id, .issue = issue, .verb = verb, .answer = answer, .source = RUN_SOURCE_SCREEN};
    run_screen_view_on_answered(&look_kit_view, &head, &event);
}

static void t_the_other_run_has_its_own_row_and_stop(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/other"),
                 "[{\"id\":\"1000\",\"t\":\"Run 1000, issue #576: Running, 0 s\","
                 "\"stop\":[{\"id\":\"1000\",\"on\":true}]}]");
    CHECK_EQ_STR(test, value_of("/stop"), "\"Stop run 1001\"");
    CHECK(test, holds_str(children_of("run_page"), "\"run_other\",\"run_card\""));
    CHECK_EQ_STR(test, value_of("/active"), "true");
    CHECK_EQ_STR(test, value_of("/earlier"), "[]");
    CHECK(test, holds(value_of("/listing"), "Two runs are at work. The form and the open issues come back here when one has ended."));
}

static void open_four(void) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    look_kit_ledger.limit = 4u;
    for (uint32_t index = 1; index < 4u; index++) {
        run_ledger_row *row = &look_kit_ledger.rows[index];
        run_ledger_set_beside(&look_kit_ledger);
        *row = look_kit_ledger.rows[0];
        row->beside = 0;
        row->run_id += index;
        look_kit_ledger.used++;
    }
    look_kit_view.run_id = look_kit_ledger.rows[3].run_id;
}

static void t_the_other_runs_each_have_a_row_newest_first(ctest_t *test) {
    open_four();
    CHECK(test, draw());
    CHECK(test, holds(value_of("/other"), "[{\"id\":\"1002\""));
    CHECK(test, holds(value_of("/other"), "Run 1001,") && holds(value_of("/other"), "Run 1000,") && !holds(value_of("/other"), "Run 1003,"));
    CHECK_EQ_STR(test, value_of("/earlier"), "[]");
    CHECK(test, holds(value_of("/listing"), "Four runs are at work. The form"));
}

static void t_a_run_of_four_that_ended_is_an_earlier_one(ctest_t *test) {
    open_four();
    look_kit_ledger.rows[1].phase = RUN_PHASE_FAILED;
    CHECK(test, draw() && holds(value_of("/other"), "Run 1001, issue #576: Failed"));
    CHECK(test, holds(value_of("/earlier"), "1001") && !holds(value_of("/earlier"), "1000"));
    CHECK_EQ_STR(test, value_of("/active"), "false");
}

static void t_one_free_place_keeps_start_on(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_RUNNING);
    look_kit_ledger.limit = 2u;
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/active"), "false");
    CHECK_EQ_STR(test, value_of("/other"), "[]");
    CHECK_EQ_STR(test, value_of("/stop"), "\"Stop\"");
    CHECK(test, !holds_str(children_of("run_page"), "run_other"));
    CHECK(test, holds_str(children_of("run_lists"), "run_issues"));
}

static void t_the_working_run_is_found_behind_ended_ones(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_READY);
    (void)add(NEWEST, LAST_ISSUE, RUN_PHASE_FAILED);
    CHECK(test, draw());
    CHECK(test, holds(value_of("/other"), "Run 1000, issue #576: Running"));
    CHECK_EQ_STR(test, value_of("/stop"), "\"Stop\"");
    CHECK(test, holds(value_of("/earlier"), "1001"));
    CHECK(test, !holds(value_of("/earlier"), "1000"));
}

static void t_the_row_says_the_state_as_the_card_does(ctest_t *test) {
    open_two(RUN_PHASE_PREPARING, RUN_PHASE_RUNNING);
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Preparing"));
    look_kit_ledger.rows[0].halt = RUN_HALT_PERSON;
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Stopping"));
    CHECK(test, holds(value_of("/other"), "\"on\":false"));
    look_kit_ledger.rows[0].halt = RUN_HALT_NONE;
    look_kit_ledger.rows[0].phase = RUN_PHASE_HARVESTING;
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Collecting the result"));
    CHECK(test, holds(value_of("/other"), "\"on\":false"));
}

static void end(uint32_t place, uint8_t phase) {
    look_kit_ledger.rows[place].phase = phase;
    look_kit_ledger.rows[place].ended_us = 2 * LOOK_KIT_SECOND;
}

static void stays_and_is_listed(ctest_t *test, const char *row) {
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/other"), row);
    CHECK(test, holds_str(children_of("run_page"), "\"run_other\",\"run_card\""));
    CHECK(test, holds(value_of("/earlier"), "\"id\":\"1000\"") && !holds(value_of("/earlier"), "stop"));
}

static void t_an_ended_neighbour_keeps_its_row_until_the_next_start(ctest_t *test) {
    static const char row[] = "[{\"id\":\"1000\",\"t\":\"Run 1000, issue #576: Failed, 1 s\",\"stop\":[{\"id\":\"1000\",\"on\":false}]}]";
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    end(0, RUN_PHASE_FAILED);
    stays_and_is_listed(test, row);
    CHECK_EQ_STR(test, value_of("/stop"), "\"Stop run 1001\"");
    end(1, RUN_PHASE_FAILED);
    stays_and_is_listed(test, row);
    (void)add(NEWEST, LAST_ISSUE, RUN_PHASE_RUNNING);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/other"), "[]");
    CHECK_EQ_STR(test, value_of("/stop"), "\"Stop\"");
    CHECK(test, holds(value_of("/earlier"), "\"id\":\"1000\"") && holds(value_of("/earlier"), "\"id\":\"1001\""));
}

static void t_the_row_says_how_the_run_ended(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    end(0, RUN_PHASE_READY);
    look_kit_ledger.rows[0].outcome = RUN_AGENT_TIMEOUT;
    look_kit_ledger.rows[0].cause = RUN_AGENT_CAUSE_WALL;
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Not finished: the agent ran out of time, 1 s"));
    end(0, RUN_PHASE_DISCARDED);
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Discarded, 1 s"));
}

static bool starts(const char *places) {
    if (!draw() || !core_str_starts_with(children_of("run_page"), core_str_from_cstr(places))) return false;
    return !holds(places, "run_card") || core_str_starts_with(children_of("run_run"), core_str_from_cstr("[\"run_status\",\"run_buttons\","));
}

static void t_one_place_keeps_the_card_on_top(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    (void)add(OLDER, LOOK_KIT_ISSUE, RUN_PHASE_RUNNING);
    CHECK(test, starts("[\"run_card\",\"run_head\","));
    end(0, RUN_PHASE_FAILED);
    CHECK(test, starts("[\"run_card\",\"run_head\",\"run_form\","));
    add(MIDDLE, OTHER_ISSUE, RUN_PHASE_RUNNING)->asked_us = 3 * LOOK_KIT_SECOND;
    CHECK(test, starts("[\"run_card\",\"run_head\","));
}

static void t_two_places_keep_the_row_until_the_next_start(ctest_t *test) {
    static const char both[] = "[\"run_other\",\"run_card\",\"run_head\",";
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_ledger.limit = 2u;
    (void)add(OLDER, LOOK_KIT_ISSUE, RUN_PHASE_RUNNING);
    CHECK(test, starts("[\"run_card\",\"run_head\",\"run_form\","));
    (void)add(MIDDLE, OTHER_ISSUE, RUN_PHASE_RUNNING);
    CHECK(test, starts(both));
    end(0, RUN_PHASE_FAILED);
    CHECK(test, starts(both));
    end(1, RUN_PHASE_FAILED);
    CHECK(test, starts(both));
    add(NEWEST, LAST_ISSUE, RUN_PHASE_RUNNING)->asked_us = 3 * LOOK_KIT_SECOND;
    CHECK(test, starts("[\"run_card\",\"run_head\",\"run_form\","));
}

static void t_a_run_that_had_ended_before_has_no_row(ctest_t *test) {
    open_two(RUN_PHASE_FAILED, RUN_PHASE_RUNNING);
    look_kit_ledger.rows[0].ended_us = LOOK_KIT_SECOND;
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/other"), "[]");
}

static void t_a_setting_back_at_one_keeps_both_rows(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    look_kit_ledger.limit = RUN_RUNS_DEFAULT;
    CHECK(test, draw());
    CHECK(test, holds(value_of("/other"), "\"stop\":[{\"id\":\"1000\",\"on\":true}]"));
    CHECK_EQ_STR(test, value_of("/can/stop"), "true");
    CHECK_EQ_STR(test, value_of("/stop"), "\"Stop run 1001\"");
    CHECK_EQ_STR(test, value_of("/active"), "true");
}

static void t_a_refused_start_says_which_is_in_the_way(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    refuse(RUN_VERB_START, RUN_ANSWER_BUSY, OLDER, LOOK_KIT_ISSUE);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/answer"), "\"Start was refused: issue #576 is being worked on already.\"");
    refuse(RUN_VERB_START, RUN_ANSWER_BUSY, MIDDLE, LAST_ISSUE);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/answer"), "\"Start was refused: two runs are going.\"");
}

static void t_a_stop_of_an_ended_run_says_so(ctest_t *test) {
    open_two(RUN_PHASE_READY, RUN_PHASE_RUNNING);
    refuse(RUN_VERB_STOP, RUN_ANSWER_WRONG_STATE, OLDER, LOOK_KIT_ISSUE);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/answer"), "\"Stop was refused: that run can no longer be stopped.\"");
    CHECK_EQ_U64(test, look_kit_view.stopping, 0u);
    CHECK_EQ_STR(test, value_of("/can/stop"), "true");
    look_kit_ledger.rows[0].phase = RUN_PHASE_HARVESTING;
    CHECK(test, draw() && holds(value_of("/answer"), "that run can no longer be stopped"));
}

static void neighbour_ends(uint8_t phase) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_ledger.limit = 2u;
    (void)add(ENDED, LAST_ISSUE, RUN_PHASE_READY);
    (void)add(OLDER, LOOK_KIT_ISSUE, RUN_PHASE_RUNNING);
    (void)add(MIDDLE, OTHER_ISSUE, RUN_PHASE_RUNNING);
    end(1, phase);
}

static void t_a_ready_neighbour_is_listed_with_publish(ctest_t *test) {
    neighbour_ends(RUN_PHASE_READY);
    stays_and_is_listed(test, "[{\"id\":\"1000\",\"t\":\"Run 1000, issue #576: Ready, 1 s\",\"stop\":[{\"id\":\"1000\",\"on\":false}]}]");
    CHECK(test, core_str_starts_with(core_str_from_cstr(value_of("/earlier")), core_str_from_cstr("[{\"id\":\"1000\",")));
    CHECK(test, holds(value_of("/earlier"), "\"publish\":[{\"id\":\"1000\"}]"));
}

static void t_a_failed_neighbour_is_listed_with_retry_and_discard(ctest_t *test) {
    neighbour_ends(RUN_PHASE_FAILED);
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Failed"));
    CHECK(test, holds(value_of("/earlier"), "\"discard\":[{\"id\":\"1000\"}],\"retry\":[{\"id\":\"1000\"}]"));
}

static void t_a_ready_neighbour_is_counted_with_the_rest(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_ledger.limit = 2u;
    for (uint32_t index = 0; index < RUN_SCREEN_EARLIER_MAX; index++) (void)add(ENDED - index, LAST_ISSUE, RUN_PHASE_READY);
    (void)add(OLDER, LOOK_KIT_ISSUE, RUN_PHASE_RUNNING);
    (void)add(MIDDLE, OTHER_ISSUE, RUN_PHASE_RUNNING);
    end(RUN_SCREEN_EARLIER_MAX, RUN_PHASE_READY);
    CHECK(test, draw());
    CHECK(test, holds(value_of("/earlier"), "{\"id\":\"more\",\"t\":\"1 more can be published."));
}

static void has_one_place(ctest_t *test, uint8_t phase, uint8_t newest) {
    open_two(phase, newest);
    look_kit_ledger.rows[0].ended_us = 2 * LOOK_KIT_SECOND;
    bool top = draw() && holds(value_of("/other"), "\"id\":\"1000\"");
    bool listed = holds(value_of("/earlier"), "\"id\":\"1000\"");
    CHECK(test, top != listed);
    CHECK_EQ_U64(test, top ? 1u : 0u, run_ledger_works(&look_kit_ledger.rows[0]) ? 1u : 0u);
}

static void t_a_run_that_was_not_at_work_has_one_place(ctest_t *test) {
    for (uint8_t phase = RUN_PHASE_PREPARING; phase <= RUN_PHASE_DISCARDED; phase++) {
        has_one_place(test, phase, RUN_PHASE_RUNNING);
        has_one_place(test, phase, RUN_PHASE_FAILED);
    }
}

static void stays_in_a_full_list(ctest_t *test, uint8_t phase) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_ledger.limit = 2u;
    (void)add(OLDER, LOOK_KIT_ISSUE, phase);
    for (uint32_t index = 0; index < RUN_SCREEN_EARLIER_MAX; index++) (void)add(ENDED - index, LAST_ISSUE, RUN_PHASE_READY);
    (void)add(MIDDLE, OTHER_ISSUE, RUN_PHASE_RUNNING);
    CHECK(test, draw() && holds(value_of("/earlier"), "\"id\":\"1000\""));
    CHECK(test, holds(value_of("/earlier"), "{\"id\":\"more\",\"t\":\"1 more can be published."));
}

static void t_a_run_being_published_or_discarded_stays_in_a_full_list(ctest_t *test) {
    stays_in_a_full_list(test, RUN_PHASE_PUBLISHING);
    stays_in_a_full_list(test, RUN_PHASE_DISCARDING);
}

static void hold(uint32_t place) {
    look_kit_ledger.rows[place].phase = RUN_PHASE_HARVESTING;
    look_kit_ledger.rows[place].stage = RUN_STAGE_HARVEST;
    look_kit_ledger.rows[place].reason = RUN_PATCH_WHY_CONTAINER;
}

static void t_a_held_neighbour_says_why(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    hold(0);
    CHECK(test, draw());
    CHECK(test, holds(value_of("/other"), "issue #576: the agent's container could not be removed\""));
    CHECK(test, holds(value_of("/other"), "\"on\":false"));
    CHECK(test, !holds(value_of("/other"), "nothing new starts"));
}

static void t_a_held_card_names_a_full_factory_only_when_it_is(ctest_t *test) {
    open_two(RUN_PHASE_FAILED, RUN_PHASE_RUNNING);
    hold(1);
    CHECK(test, draw() && holds(value_of("/why"), "Nothing is collected: the agent's container"));
    CHECK(test, !holds_str(children_of("run_page"), "run_other"));
    look_kit_ledger.limit = 1;
    CHECK(test, draw() && holds(value_of("/why"), "Nothing is collected and nothing new starts: the agent's container"));
}

static void t_a_start_refused_because_of_a_held_run_names_it(ctest_t *test) {
    const char *held = "Start was refused: run 1000's container is stuck.";
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    hold(0);
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    look_kit_view.refused_issue = LAST_ISSUE;
    CHECK(test, draw() && holds(value_of("/answer"), held));
    look_kit_view.refused_issue = OTHER_ISSUE;
    CHECK(test, draw() && holds(value_of("/answer"), "Start was refused: issue #577 is being worked on already."));
    end(1, RUN_PHASE_FAILED);
    look_kit_view.refused_issue = LOOK_KIT_ISSUE;
    CHECK(test, draw() && holds(value_of("/answer"), held));
    look_kit_ledger.rows[0].phase = RUN_PHASE_RUNNING;
    CHECK(test, draw() && holds(value_of("/answer"), "Start was refused: issue #576 is being worked on already."));
}

static void t_the_refused_run_is_kept_from_the_answer(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    row->verdict = RUN_PATCH_GOOD;
    ev_head head = {0};
    run_answered answered = {.run_id = row->run_id, .verb = RUN_VERB_DISCARD, .source = RUN_SOURCE_SCREEN, .answer = RUN_ANSWER_UNREAD};
    run_screen_view_on_answered(&look_kit_view, &head, &answered);
    CHECK(test, draw() && holds(value_of("/answer"), "its patch can still be published and was only just opened"));
}

static void t_stopping_lasts_as_long_as_the_run(ctest_t *test) {
    open_two(RUN_PHASE_RUNNING, RUN_PHASE_RUNNING);
    look_kit_ledger.rows[0].halt = RUN_HALT_PERSON;
    CHECK(test, draw() && holds(value_of("/other"), "issue #576: Stopping"));
    end(0, RUN_PHASE_READY);
    look_kit_ledger.rows[0].cause = RUN_AGENT_CAUSE_STOPPED;
    look_kit_view.now_us = 3600ll * LOOK_KIT_SECOND;
    CHECK(test, draw() && !holds(value_of("/other"), "Stopping") && !holds(value_of("/earlier"), "Stopping"));
    CHECK(test, holds(value_of("/other"), "agent was stopped"));
    CHECK(test, holds(value_of("/earlier"), "agent was stopped"));
}

static void t_the_buttons_of_the_card_belong_to_its_run(ctest_t *test) {
    open_two(RUN_PHASE_FAILED, RUN_PHASE_RUNNING);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/card"), "[{\"id\":\"1001\"}]");
    CHECK(test, holds_str(children_of("run_buttons"), "\"path\":\"/card\",\"componentId\":\"run_acts\""));
    CHECK(test, presses_by_id(test) >= 8u);
    end(1, RUN_PHASE_FAILED);
    (void)add(NEWEST, LAST_ISSUE, RUN_PHASE_RUNNING);
    CHECK(test, draw());
    CHECK_EQ_STR(test, value_of("/card"), "[{\"id\":\"1002\"}]");
}

CTEST_SUITE("run_two",
            {"the_other_runs_each_have_a_row_newest_first", t_the_other_runs_each_have_a_row_newest_first},
            {"a_run_of_four_that_ended_is_an_earlier_one", t_a_run_of_four_that_ended_is_an_earlier_one},
            {"the_other_run_has_its_own_row_and_stop", t_the_other_run_has_its_own_row_and_stop},
            {"one_free_place_keeps_start_on", t_one_free_place_keeps_start_on},
            {"the_working_run_is_found_behind_ended_ones", t_the_working_run_is_found_behind_ended_ones},
            {"the_row_says_the_state_as_the_card_does", t_the_row_says_the_state_as_the_card_does},
            {"one_place_keeps_the_card_on_top", t_one_place_keeps_the_card_on_top},
            {"two_places_keep_the_row_until_the_next_start", t_two_places_keep_the_row_until_the_next_start},
            {"a_run_that_had_ended_before_has_no_row", t_a_run_that_had_ended_before_has_no_row},
            {"a_setting_back_at_one_keeps_both_rows", t_a_setting_back_at_one_keeps_both_rows},
            {"a_refused_start_says_which_is_in_the_way", t_a_refused_start_says_which_is_in_the_way},
            {"a_stop_of_an_ended_run_says_so", t_a_stop_of_an_ended_run_says_so},
            {"a_ready_neighbour_is_listed_with_publish", t_a_ready_neighbour_is_listed_with_publish},
            {"a_failed_neighbour_is_listed_with_retry_and_discard", t_a_failed_neighbour_is_listed_with_retry_and_discard},
            {"a_ready_neighbour_is_counted_with_the_rest", t_a_ready_neighbour_is_counted_with_the_rest},
            {"an_ended_neighbour_keeps_its_row_until_the_next_start", t_an_ended_neighbour_keeps_its_row_until_the_next_start},
            {"the_row_says_how_the_run_ended", t_the_row_says_how_the_run_ended},
            {"a_run_that_was_not_at_work_has_one_place", t_a_run_that_was_not_at_work_has_one_place},
            {"a_run_being_published_or_discarded_stays_in_a_full_list", t_a_run_being_published_or_discarded_stays_in_a_full_list},
            {"a_held_neighbour_says_why", t_a_held_neighbour_says_why},
            {"a_held_card_names_a_full_factory_only_when_it_is", t_a_held_card_names_a_full_factory_only_when_it_is},
            {"a_start_refused_because_of_a_held_run_names_it", t_a_start_refused_because_of_a_held_run_names_it},
            {"the_refused_run_is_kept_from_the_answer", t_the_refused_run_is_kept_from_the_answer},
            {"stopping_lasts_as_long_as_the_run", t_stopping_lasts_as_long_as_the_run},
            {"the_buttons_of_the_card_belong_to_its_run", t_the_buttons_of_the_card_belong_to_its_run})
