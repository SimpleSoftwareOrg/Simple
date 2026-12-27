#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WALK_STEPS = 16, WALK_ROUNDS = 6 };

typedef struct walk_lists {
    walk_step steps[WALK_STEPS];
    uint32_t count;
    uint32_t looks;
    uint32_t neighbours;
    uint32_t twins;
    uint32_t own;
} walk_lists;

static walk_verdict verdict;
static walk_lists lists;
static bool walk_strict_mode;

static void walk_keep_anyway(uint32_t rule, const char *words, const char *more) {
    walk_finding *finding;
    char whole[WALK_WORDS] = "";
    (void)snprintf(whole, sizeof whole, "%s%.250s", words, more);
    for (uint32_t index = 0; index < verdict.count; index++) {
        if (verdict.found[index].rule == rule && strcmp(verdict.found[index].words, whole) == 0) return;
    }
    if (verdict.count >= WALK_FOUND) return;
    finding = &verdict.found[verdict.count];
    verdict.count++;
    finding->rule = rule;
    memcpy(finding->words, whole, sizeof whole);
    memcpy(finding->trail, walk_now()->trail, sizeof finding->trail);
}

static void walk_keep(uint32_t rule, const char *words, const char *more) {
    if (walk_is_excused(rule)) verdict.hushed = 1;
    else walk_keep_anyway(rule, words, more);
}

static void walk_keep_played(void) {
    const walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->finding_count; index++) walk_keep_anyway(world->findings[index].rule, "", world->findings[index].words);
    if (world->hushed != 0) verdict.hushed = 1;
    if (world->has_lied != 0) verdict.is_half_judged = 1;
}

static void walk_copy_word(const char *from, char *word, size_t room) {
    size_t length = strspn(from, "abcdefghijklmnopqrstuvwxyz_0123456789");
    if (length >= room) length = room - 1u;
    memcpy(word, from, length);
    word[length] = '\0';
}

static bool walk_is_of_a_draft(const walk_step *step) {
    return strstr(step->row, "kind=draft_wait") != NULL;
}

static bool walk_has_step(const walk_step *step) {
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *other = &lists.steps[index];
        if (walk_is_of_a_draft(other) != walk_is_of_a_draft(step) || other->is_alert != step->is_alert) continue;
        if (strcmp(other->name, step->name) == 0 && strcmp(other->pub_id, step->pub_id) == 0) return true;
    }
    return false;
}

static const char *walk_id_after(const char *row) {
    static const char *const WORDS[] = {"action=resolve pub_id=", "outcome \"online\" and pub_id ", "action=manual_posted pub_id="};
    if (strncmp(row, "pub ", 4) == 0 && strstr(row, WORDS[0]) == NULL) return row + 4;
    for (size_t index = 0; index < sizeof WORDS / sizeof WORDS[0]; index++) {
        const char *found = strstr(row, WORDS[index]);
        if (found != NULL) return found + strlen(WORDS[index]);
    }
    return NULL;
}

static void walk_add_step(const char *name, const char *row, uint8_t is_alert, uint8_t is_first) {
    static walk_step step;
    const char *pub_id = walk_id_after(row);
    memset(&step, 0, sizeof step);
    walk_copy_word(name, step.name, sizeof step.name);
    if (pub_id != NULL) walk_copy_word(pub_id, step.pub_id, sizeof step.pub_id);
    (void)snprintf(step.row, sizeof step.row, "%s", row);
    step.is_alert = is_alert;
    step.is_first = is_first;
    if (walk_has_step(&step) || lists.count >= WALK_STEPS) return;
    lists.steps[lists.count] = step;
    lists.count++;
}

static bool walk_is_an_act(const char *name) {
    static const char *const ACTS[] = {"approve", "edit", "schedule", "resolve", "withdraw", "reject", "route_ids_set",
                                       "switch_set", "manual_posted", "manual_skip"};
    for (size_t index = 0; index < sizeof ACTS / sizeof ACTS[0]; index++) {
        if (strncmp(name, ACTS[index], strlen(ACTS[index])) == 0) return true;
    }
    return false;
}

static const char *walk_called_act(const char *row) {
    const char *call = walk_says(row, "do not call") ? NULL : strstr(row, "call ");
    while (call != NULL && !walk_is_an_act(call + 5)) call = strstr(call + 5, "call ");
    if (call == NULL && walk_says(row, "then approve it")) return "call approve";
    return call;
}

static void walk_read_action(const char *row, const char *name, uint8_t is_alert) {
    const char *call = walk_called_act(row);
    walk_add_step(name, row, is_alert, 1);
    if (strncmp(name, "resolve", 7) == 0 && walk_says(row, "or call withdraw")) walk_add_step("withdraw", row, is_alert, 0);
    if (strncmp(name, "show", 4) == 0 && call != NULL) walk_add_step(call + 5, row, is_alert, 0);
    if (strncmp(name, "manual_posted", 13) == 0 && walk_says(row, "or manual_skip")) walk_add_step("manual_skip", row, is_alert, 0);
}

static bool walk_is_a_row(const char *row) {
    return strncmp(row, "alert ", 6) == 0 || strncmp(row, "post ", 5) == 0 || strncmp(row, "pub ", 4) == 0;
}

static void walk_read_own_row(const char *row, uint8_t is_alert) {
    const char *action = strstr(row, " action=");
    if (walk_is_the_neighbour(row) || walk_says(row, "kind=week_batch_incomplete")) return;
    if (walk_is_a_row(row)) lists.own += 1u;
    if (action != NULL) walk_read_action(row, action + 8, is_alert);
}

static void walk_read_row(const char *line, size_t length, uint8_t is_alert) {
    static char row[WALK_ROW];
    if (length >= sizeof row) length = sizeof row - 1u;
    memcpy(row, line, length);
    row[length] = '\0';
    if (walk_says(row, " action=") && walk_names_the_neighbour(row)) lists.neighbours += 1u;
    if (walk_is_of_the_twin(row)) lists.twins += 1u;
    if (!walk_is_of_the_twin(row) && !walk_is_of_another_post(row)) walk_read_own_row(row, is_alert);
}

static bool walk_is_unsettled(const walk_call *lost) {
    return lost->is_open != 0 && !(walk_event_is_over() && lost->method == WALK_EDIT);
}

static bool walk_answer_is_lost(void) {
    const walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->lost_count; index++) {
        if (walk_is_unsettled(&world->lost[index])) return true;
    }
    return false;
}

static void walk_read_nothing_to_do(const char *where) {
    walk_judge_words(where, approval_kit_reply());
    static const char *const WORDS[] = {"othing to do", "do=nothing, the event", "othing has to be done"};
    for (size_t index = 0; index < sizeof WORDS / sizeof WORDS[0]; index++) {
        const char *line = strstr(approval_kit_reply(), WORDS[index]);
        const bool is_open = walk_answer_is_lost() || (index < 2u && walk_now()->call.is_open != 0);
        if (line == NULL || !is_open) continue;
        while (line > approval_kit_reply() && line[-1] != '\n') line--;
        walk_keep(WALK_RULE_NOTHING_TO_DO, where, line);
    }
}

static void walk_read_list(ctest_t *test, uint16_t tool, uint8_t is_alert) {
    const char *line;
    posting_kit_true(test, approval_kit_tool(test, tool, "{}"), __LINE__);
    walk_read_nothing_to_do(is_alert != 0 ? "alerts: " : "waiting: ");
    if (is_alert == 0 && walk_strict_mode) walk_judge_settings_waiting(approval_kit_reply());
    if (walk_says(approval_kit_reply(), "looking") || walk_says(approval_kit_reply(), "asked once more")) lists.looks += 1u;
    for (line = approval_kit_reply(); *line != '\0'; line += strcspn(line, "\n") + (strchr(line, '\n') != NULL ? 1u : 0u)) {
        walk_read_row(line, strcspn(line, "\n"), is_alert);
    }
}

static void walk_read_lists(ctest_t *test) {
    memset(&lists, 0, sizeof lists);
    walk_read_list(test, POSTING_TOOL_ALERTS, 1);
    walk_read_list(test, POSTING_TOOL_WAITING, 0);
}

static bool walk_names_an_act(const walk_step *step) {
    if (walk_is_an_act(step->name)) return true;
    return !walk_notice_lasts(step->row) && (strcmp(step->name, "show") == 0 && walk_says(step->row, "by hand") && walk_called_act(step->row) == NULL);
}

static const walk_step *walk_first_act(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        if (lists.steps[index].is_alert != 0 && walk_names_an_act(&lists.steps[index])) return &lists.steps[index];
    }
    return NULL;
}

bool walk_take_named(ctest_t *test, const char *name) {
    static walk_step step;
    walk_read_lists(test);
    for (uint32_t index = 0; index < lists.count; index++) {
        if (strcmp(lists.steps[index].name, name) != 0) continue;
        step = lists.steps[index];
        return walk_take(test, &step);
    }
    return false;
}

bool walk_answers_falsely(ctest_t *test) {
    static walk_step step;
    walk_run();
    if (walk_now()->call.is_open != 0) return false;
    walk_read_lists(test);
    for (uint32_t index = 0; index < lists.count; index++) {
        if (strcmp(lists.steps[index].name, "resolve") != 0) continue;
        step = lists.steps[index];
        return walk_lie(test, &step);
    }
    return false;
}

static bool walk_somebody_is_asked(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *step = &lists.steps[index];
        if (walk_names_an_act(step) || walk_notice_lasts(step->row) || (step->is_alert == 0 && strcmp(step->name, "show") == 0)) return true;
    }
    return false;
}

static bool walk_came_too_late(const walk_world *world) {
    if (walk_has_no_event() || walk_clock() < world->start_utc) return false;
    return lists.count > 0 || world->is_unapproved != 0 || world->is_approved_late != 0 || walk_is_in_a_week();
}

static const char *walk_wrong_online(const walk_world *world) {
    if (walk_online() > 1u) return "two messages are online";
    if (world->status == WALK_HIDDEN) return "it is online and its event is hidden";
    return walk_is_wanted() ? walk_old_words() : NULL;
}

static const char *walk_lost_post(const walk_world *world) {
    if (walk_waits_for_approval() && (walk_online() > 0 || !walk_came_too_late(world))) return "a new text waits for its approval";
    if (world->is_told != 0) return NULL;
    if (walk_answer_is_lost()) return "the channel's answer is lost";
    if (walk_online() > 0) return walk_wrong_online(world);
    return walk_is_wanted() && !walk_came_too_late(world) ? "it is wanted and not online" : NULL;
}

static bool walk_tells_how_to_end(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *step = &lists.steps[index];
        if (step->is_alert == 0 || walk_is_of_a_draft(step) || strcmp(step->name, "manual_posted") == 0) continue;
        if (strcmp(step->name, "withdraw") == 0 || strcmp(step->name, "resolve") == 0 || walk_says(step->row, "by hand")) return true;
    }
    return lists.looks > 0;
}

static void walk_judge_end(ctest_t *test, const char *when) {
    static char words[WALK_WORDS];
    const char *lost = walk_lost_post(walk_now());
    if (lost != NULL && lists.looks == 0 && !walk_somebody_is_asked()) {
        (void)snprintf(words, sizeof words, "%s: ", when);
        walk_keep(WALK_RULE_LOST_POST, words, lost);
    }
    if (walk_is_to_go() && walk_now()->is_told == 0 && !walk_tells_how_to_end()) {
        walk_keep(WALK_RULE_LOST_POST, when, ": it should be gone, is online, and no alert says how to end it");
    }
    if (walk_week_is_left_behind() && lists.neighbours == 0) walk_keep(WALK_RULE_LOST_POST, when, ": the week's other post is approved and not sent");
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    walk_read_nothing_to_do("show: ");
    if (walk_shown_text(approval_kit_reply()) != walk_now()->draft_text) {
        walk_keep(WALK_RULE_LOST_POST, when, ": show has another text than the one written last");
    }
}

static void walk_judge_rows_left(const char *first) {
    static char words[WALK_WORDS];
    (void)snprintf(words, sizeof words, "a row stays after %s: ", first);
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *step = &lists.steps[index];
        if (step->is_alert == 0 || walk_notice_lasts(step->row) || walk_says(step->row, "the event has begun, nothing to do") ||
            walk_says(step->row, "publish the event in the calendar first")) continue;
        walk_keep(WALK_RULE_NO_END, words, step->row);
    }
}

static void walk_judge_advice(const walk_step *step) {
    if (walk_now()->deletions == 0 && walk_says(step->row, "answer to a deletion")) {
        walk_keep(WALK_RULE_LOST_POST, "a row speaks of a deletion that was never asked: ", step->row);
    }
    if (walk_asks_to_remove_a_wanted_post(step->row)) {
        walk_keep(WALK_RULE_LOST_POST, "a wanted post is to be removed by hand: ", walk_what_to_do(step->row));
        return;
    }
    if (step->is_alert == 0 || step->is_first == 0 || strcmp(step->name, "withdraw") != 0) return;
    if (walk_is_fair_to_withdraw(step->row)) return;
    walk_keep(WALK_RULE_LOST_POST, "a wanted post is to be withdrawn: ", step->row);
}

static void walk_judge_every_advice(void) {
    for (uint32_t index = 0; index < lists.count; index++) walk_judge_advice(&lists.steps[index]);
}

static const char *walk_lasting_row(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        if (walk_notice_lasts(lists.steps[index].row)) return lists.steps[index].row;
    }
    return NULL;
}

static void walk_judge_a_lasting_notice(ctest_t *test) {
    const char *row = walk_lasting_row();
    if (row == NULL) return;
    if (!walk_may_leave_a_notice()) walk_keep(WALK_RULE_NO_END, "a notice stays, and Simple or a call could end it: ", walk_what_to_do(row));
    walk_correct_by_hand();
    if (!walk_event_is_over() && !walk_act(test, 'O')) return;
    walk_settle(test);
    walk_read_lists(test);
    if (lists.own > 0) walk_keep(WALK_RULE_NO_END, "a notice stays after the event is over: ", lists.count > 0 ? lists.steps[0].row : "");
}

static void walk_follow_refused(const char *first, const walk_step *step) {
    static char words[WALK_WORDS];
    (void)snprintf(words, sizeof words, "after %s, %s is refused: %.80s; its row: ", first, step->name, approval_kit_reply());
    walk_keep(WALK_RULE_NAMED_STEP, words, step->row);
}

static void walk_follow_ended(ctest_t *test, const char *first) {
    static char words[WALK_WORDS];
    walk_judge_rows_left(first);
    (void)snprintf(words, sizeof words, "after %s and the steps that follow", first);
    walk_judge_end(test, words);
    walk_judge_a_lasting_notice(test);
}

static void walk_follow(ctest_t *test, const char *first) {
    static walk_step step;
    for (uint32_t round = 0; round < WALK_ROUNDS; round++) {
        const walk_step *next;
        walk_settle(test);
        walk_read_lists(test);
        walk_judge_every_advice();
        next = walk_first_act();
        if (next == NULL) {
            walk_follow_ended(test, first);
            return;
        }
        step = *next;
        if (walk_take(test, &step)) continue;
        walk_follow_refused(first, &step);
        return;
    }
    walk_keep(WALK_RULE_NO_END, "the alerts never end; the last row: ", step.row);
}

static void walk_try_steps(ctest_t *test, const char *story) {
    static walk_lists named;
    static char reply[WALK_WORDS];
    named = lists;
    for (uint32_t index = 0; index < named.count; index++) {
        const walk_step *step = &named.steps[index];
        if (!walk_names_an_act(step) || !walk_play(test, story)) continue;
        walk_judge_advice(step);
        if (walk_take(test, step)) {
            walk_follow(test, step->name);
            walk_keep_played();
            continue;
        }
        (void)snprintf(reply, sizeof reply, "%s: %.200s", step->name, approval_kit_reply());
        walk_keep(WALK_RULE_NAMED_STEP, step->is_alert != 0 ? "alerts names a step that is refused: " : "waiting names a step that is refused: ", reply);
    }
}

static bool walk_number_is_known(void) {
    const walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->lost_count; index++) {
        if (world->lost[index].is_open != 0 && world->lost[index].method == WALK_SEND) return false;
    }
    return true;
}

static void walk_judge_withdrawn(ctest_t *test) {
    walk_settle(test);
    walk_keep_played();
    walk_read_lists(test);
    if (walk_online() > 0 && walk_now()->is_told == 0 && !walk_tells_how_to_end()) {
        walk_keep(WALK_RULE_WITHDRAW, "withdrawn, everything answered, still online and no row says how to end it", "");
    }
    if (walk_online() > 0) return;
    for (uint32_t index = 0; index < lists.count; index++) {
        if (lists.steps[index].is_alert != 0) walk_keep(WALK_RULE_ONE_DELETION, "the message is gone and an alert stays: ", lists.steps[index].row);
    }
}

static bool walk_refuses_with_a_way_out(void) {
    if (walk_strict_mode) return false;
    return walk_is_to_go() && approval_kit_says("by hand") && approval_kit_says("call resolve with pub_id=") && approval_kit_says("not_online");
}

static void walk_try_withdraw(ctest_t *test, const char *story, bool is_settled) {
    static char reply[WALK_WORDS];
    if (!walk_play(test, story)) return;
    if (is_settled) walk_settle(test);
    if (walk_online() == 0 || !walk_number_is_known()) return;
    if (walk_now()->is_withdrawn != 0 && walk_now()->is_unapproved == 0) return;
    if (walk_act(test, 'w') || walk_refuses_with_a_way_out()) {
        walk_judge_withdrawn(test);
        return;
    }
    (void)snprintf(reply, sizeof reply, "%.200s", approval_kit_reply());
    walk_keep(WALK_RULE_WITHDRAW, "a message is online and withdraw is refused: ", reply);
}

bool walk_take_first(ctest_t *test) {
    static walk_step step;
    const walk_step *next;
    walk_settle(test);
    walk_read_lists(test);
    next = walk_first_act();
    if (next == NULL) return false;
    step = *next;
    return walk_take(test, &step);
}

static bool walk_names_the_place(ctest_t *test, uint16_t tool) {
    posting_kit_true(test, approval_kit_tool(test, tool, "{}"), __LINE__);
    return approval_kit_says("action=route_ids_set");
}

static bool walk_own_row_says(const char *words) {
    static char row[WALK_ROW];
    char own[WALK_HEX];
    walk_name_post(own);
    for (const char *line = approval_kit_reply(); line != NULL; line = strchr(line, '\n')) {
        line += *line == '\n' ? 1 : 0;
        (void)snprintf(row, sizeof row, "%.*s", posting_kit_int(strcspn(line, "\n")), line);
        if (walk_says(row, own) && walk_says(row, words)) return true;
    }
    return false;
}

static bool walk_approval_has_ended(ctest_t *test) {
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"), __LINE__);
    if (!walk_own_row_says("the place this post goes to was changed")) return false;
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"), __LINE__);
    return walk_own_row_says("action=approve");
}

static void walk_judge_no_place(ctest_t *test) {
    const walk_world *world = walk_now();
    if (world->place != WALK_PLACE_NONE || world->call.is_open != 0 || walk_online() > 0 || !walk_is_wanted() || walk_answer_is_lost()) return;
    if (walk_names_the_place(test, POSTING_TOOL_ALERTS) && walk_names_the_place(test, POSTING_TOOL_WAITING)) return;
    if (walk_approval_has_ended(test)) return;
    walk_keep(WALK_RULE_LOST_POST, "an approved post has no destination, and a list does not say so", "");
}

static void walk_judge_the_week(ctest_t *test) {
    const walk_world *world = walk_now();
    const walk_message *message = &world->messages[0];
    if (!walk_is_in_a_week() || world->message_count != 1u || message->is_online == 0 || message->may_go != 0) return;
    if ((world->flags & EDITORIAL_CHAN_CAN_EDIT) == 0) return;
    posting_kit_true(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"), __LINE__);
    if (!approval_kit_says("state=held")) return;
    walk_keep(WALK_RULE_LOST_POST, "the post is live, and the week still holds back ",
              world->neighbour_state == WALK_NEIGHBOUR_APPROVED ? "its other post" : "the correction");
}

static void walk_judge_the_end(ctest_t *test) {
    walk_settle(test);
    walk_keep_played();
    walk_judge_no_place(test);
    walk_read_lists(test);
    walk_judge_every_advice();
    walk_judge_end(test, "at the end");
    walk_judge_twin(lists.twins > 0);
    walk_judge_a_lasting_notice(test);
    walk_keep_played();
}

const walk_verdict *walk_judge_from_here(ctest_t *test) {
    memset(&verdict, 0, sizeof verdict);
    verdict.is_played = 1;
    walk_judge_the_end(test);
    return &verdict;
}

static const walk_verdict *walk_judge_with_mode(ctest_t *test, const char *story, bool is_strict) {
    walk_strict_mode = is_strict;
    memset(&verdict, 0, sizeof verdict);
    if (!walk_play(test, story)) return &verdict;
    verdict.is_played = 1;
    walk_keep_played();
    walk_judge_the_week(test);
    walk_read_lists(test);
    if (is_strict) walk_keep_played();
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    walk_read_nothing_to_do("show: ");
    walk_try_steps(test, story);
    walk_try_withdraw(test, story, false);
    walk_try_withdraw(test, story, true);
    if (walk_play(test, story)) walk_judge_the_end(test);
    return &verdict;
}

const walk_verdict *walk_judge(ctest_t *test, const char *story) {
    return walk_judge_with_mode(test, story, false);
}

const walk_verdict *walk_judge_strict(ctest_t *test, const char *story) {
    const walk_verdict *result = walk_judge_with_mode(test, story, true);
    walk_strict_mode = false;
    return result;
}
