#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { FILES = 3, ADDED = 120, REMOVED = 4, OLDER_RUN = 990 };

static run_ledger_row *open_run(uint8_t phase) {
    run_ledger_row *row = look_kit_open(phase);
    look_kit_list("576\tREADME: name the licence\n577\tSay \"hello\"\n", 2u);
    return row;
}

static run_ledger_row *open_result(uint8_t phase) {
    run_ledger_row *row = open_run(phase);
    row->files = FILES;
    row->added = ADDED;
    row->removed = REMOVED;
    row->has_report = 1;
    row->said.status = RUN_SAID_UNREAD;
    look_kit_rows("M 100 2 README.md\nA 20 2 docs/b.md\n");
    return row;
}

static bool offers(const char *buttons) {
    return look_kit_emits() && look_kit_has(buttons);
}

static void t_only_buttons_that_work_are_shown(ctest_t *test) {
    run_ledger_row *row = open_run(RUN_PHASE_PREPARING);
    CHECK(test, offers("\"children\":[\"run_stop\"]"));
    look_kit_view.stopping = 1;
    CHECK(test, offers("\"children\":[\"run_stop\"]"));
    row->phase = RUN_PHASE_HARVESTING;
    CHECK(test, offers("[\"run_status\",\"run_spent\",\"run_why\",\"run_body\"]"));
    row->phase = RUN_PHASE_FAILED;
    CHECK(test, offers("\"children\":[\"run_stopped\",\"run_retry\",\"run_discard\"]") && look_kit_has("\"why\":\"Publish is off, the run failed: "));
    row = open_result(RUN_PHASE_READY);
    row->patch_bytes = LOOK_KIT_BYTES;
    row->patch[0] = 1;
    CHECK(test, offers("[\"run_publish\",\"run_show\",\"run_said\",\"run_retry\",\"run_drop\"]"));
    row->refused = RUN_WHY_SECRET;
    CHECK(test, offers("[\"run_show\",\"run_said\",\"run_retry\",\"run_discard\"]") && look_kit_has("\"why\":\"Publish is off, publishing failed: "));
    row->phase = RUN_PHASE_DISCARDED;
    CHECK(test, offers("[\"run_show\",\"run_said\",\"run_retry\"]"));
}

static void t_retry_does_not_come_where_stop_was(ctest_t *test) {
    run_ledger_row *row = open_run(RUN_PHASE_RUNNING);
    CHECK(test, offers("\"children\":[\"run_stop\"]") && look_kit_has("\"path\":\"/can/stop\",\"value\":true"));
    row->phase = RUN_PHASE_READY;
    row->verdict = RUN_PATCH_EMPTY;
    row->cause = RUN_AGENT_CAUSE_STOPPED;
    CHECK(test, offers("\"children\":[\"run_stopped\",\"run_retry\",\"run_discard\"]"));
    CHECK(test, look_kit_has("\"path\":\"/can/stop\",\"value\":false"));
    row->has_report = 1;
    row->said.status = RUN_SAID_UNREAD;
    CHECK(test, offers("\"children\":[\"run_said\",\"run_retry\",\"run_discard\"]"));
    row->said.status = 0;
    row->phase = RUN_PHASE_DISCARDED;
    CHECK(test, offers("\"children\":[\"run_stopped\",\"run_retry\"]"));
}

static void open_three(uint8_t verdict) {
    run_ledger_row *rows = open_run(RUN_PHASE_READY);
    rows[0].verdict = verdict;
    look_kit_ledger.used = 4;
    for (uint32_t index = 1; index < look_kit_ledger.used; index++) rows[index] = rows[0];
    for (uint32_t index = 0; index < look_kit_ledger.used; index++) rows[index].run_id = OLDER_RUN + index;
    look_kit_view.run_id = OLDER_RUN + 3u;
}

static void t_a_patch_that_can_be_published_is_never_discarded_at_once(ctest_t *test) {
    open_three(RUN_PATCH_GOOD);
    CHECK(test, offers("\"publish\":[{\"id\":\"992\"}],\"drop\":[{\"id\":\"992\"}],\"discard\":[],") &&
                    look_kit_has("\"publish\":[{\"id\":\"990\"}],\"drop\":[{\"id\":\"990\"}],\"discard\":[],"));
    CHECK(test, !look_kit_has("\"discard\":[{") && !look_kit_has("\"run_discard\"]"));
}

static void t_a_row_keeps_its_place_after_a_discard(ctest_t *test) {
    static const char rest[] = "\"discard\":[{\"id\":\"991\"}],\"retry\":[{\"id\":\"991\"}]},{\"id\":\"990\",\"t\":\"";
    open_three(RUN_PATCH_EMPTY);
    CHECK(test, offers("\"discard\":[{\"id\":\"992\"}],\"retry\":[{\"id\":\"992\"}]},{\"id\":\"991\",\"t\":\"") && look_kit_has(rest));
    look_kit_ledger.rows[2].phase = RUN_PHASE_DISCARDING;
    CHECK(test, offers("\"earlier\":[{\"id\":\"992\",\"t\":\"#576 README: name the licence, Discarding\","
                       "\"publish\":[],\"drop\":[],\"discard\":[],\"retry\":[]},"));
    CHECK(test, look_kit_has(rest));
    look_kit_ledger.rows[2].phase = RUN_PHASE_DISCARDED;
    CHECK(test, offers("\"earlier\":[{\"id\":\"992\",\"t\":\"#576 README: name the licence, Discarded\",\"publish\":[],\"drop\":[],\"discard\":[],"
                       "\"retry\":[{\"id\":\"992\"}]},"));
    CHECK(test, look_kit_has(rest));
}

static bool form_is(uint32_t limit, uint32_t working, bool there, const char *line) {
    run_ledger_row *row = open_run(RUN_PHASE_READY);
    look_kit_ledger.used = 2;
    row[1] = row[0];
    row[0].run_id = OLDER_RUN;
    look_kit_ledger.limit = limit;
    for (uint32_t index = 0; index < working; index++) row[index].phase = RUN_PHASE_RUNNING;
    if (!look_kit_emits() || !look_kit_has(line)) return false;
    if (look_kit_has("\"run_head\",\"run_form\",") != there || look_kit_has("\"id\":\"576\"") != there) return false;
    return look_kit_has("\"active\":false") == there;
}

static void t_the_form_is_there_while_a_run_may_start(ctest_t *test) {
    static const char one[] = "\"listing\":\"One run is at work. ";
    static const char two[] = "\"listing\":\"Two runs are at work. ";
    static const char list[] = "\"listing\":\"Open issues: 2 listed.\"";
    CHECK(test, form_is(1, 0, true, list) && form_is(1, 1, false, one) && form_is(1, 0, true, list));
    CHECK(test, form_is(2, 0, true, list) && form_is(2, 1, true, list) && form_is(2, 2, false, two));
    CHECK(test, form_is(2, 1, true, list));
    CHECK(test, form_is(1, 2, false, two));
}

static void beside_a_working_run(void) {
    look_kit_ledger.rows[1] = look_kit_ledger.rows[0];
    look_kit_ledger.rows[0].phase = RUN_PHASE_RUNNING;
    look_kit_ledger.rows[1].run_id++;
    look_kit_ledger.used = 2;
    look_kit_ledger.limit = 2;
}

static void t_a_button_comes_after_the_value_it_checks(ctest_t *test) {
    (void)open_result(RUN_PHASE_READY);
    beside_a_working_run();
    CHECK(test, look_kit_emits() && look_kit_has("\"on\":true") && look_kit_checks_known_values(false));
    (void)look_kit_patch(0, 1);
    CHECK(test, look_kit_emits() && look_kit_has("\"publish\":true") && look_kit_checks_known_values(true));
    look_kit_patch(1, 2)->what = RUN_SHOW_SAID;
    CHECK(test, look_kit_emits() && look_kit_checks_known_values(true));
}

static bool turns(const char *part) {
    return look_kit_turns() && !look_kit_has("\"createSurface\"") && look_kit_has(part) && look_kit_values_lead();
}

static void t_a_page_opened_later_sends_its_values_first(ctest_t *test) {
    (void)open_result(RUN_PHASE_READY);
    CHECK(test, look_kit_emits() && look_kit_values_lead());
    (void)look_kit_patch(0, 1);
    CHECK(test, turns("\"patch_publish\""));
    look_kit_patch(1, 2)->what = RUN_SHOW_SAID;
    CHECK(test, turns("\"patch_close\""));
    look_kit_view.patch.open = 0;
    CHECK(test, turns("\"run_card\""));
}

static void t_a_refused_start_shows_without_a_run_and_moves_no_list(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    CHECK(test, look_kit_emits() && look_kit_has("[\"run_head\",\"run_form\",\"run_listing\",\"run_lists\"]"));
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BAD_LIMIT;
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("Start was refused: minutes go from 1 to 60 and steps from 1 to 500."));
    look_kit_view.answer = RUN_ANSWER_UNREAD;
    CHECK(test, look_kit_emits());
    CHECK(test, look_kit_has("[\"run_head\",\"run_form\",\"run_listing\",\"run_lists\",\"run_answer\"]"));
}

CTEST_SUITE("run_offer",
            {"only_buttons_that_work_are_shown", t_only_buttons_that_work_are_shown},
            {"retry_does_not_come_where_stop_was", t_retry_does_not_come_where_stop_was},
            {"a_patch_that_can_be_published_is_never_discarded_at_once", t_a_patch_that_can_be_published_is_never_discarded_at_once},
            {"a_row_keeps_its_place_after_a_discard", t_a_row_keeps_its_place_after_a_discard},
            {"a_button_comes_after_the_value_it_checks", t_a_button_comes_after_the_value_it_checks},
            {"a_page_opened_later_sends_its_values_first", t_a_page_opened_later_sends_its_values_first},
            {"the_form_is_there_while_a_run_may_start", t_the_form_is_there_while_a_run_may_start},
            {"a_refused_start_shows_without_a_run_and_moves_no_list", t_a_refused_start_shows_without_a_run_and_moves_no_list})
