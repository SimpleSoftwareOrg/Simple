#include "systems/posting/system/tests/posting_walk_rules.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WALK_STEPS = 16, WALK_NAME = 16, WALK_ROW = 1024, WALK_ROUNDS = 6 };

typedef struct walk_step {
    char name[WALK_NAME];
    char pub_id[WALK_HEX];
    char row[WALK_ROW];
    uint8_t is_alert;
    uint8_t is_first;
    uint8_t reserved[5];
} walk_step;

typedef struct walk_lists {
    walk_step steps[WALK_STEPS];
    uint32_t count;
    uint32_t looks;
    uint32_t neighbours;
} walk_lists;

static walk_verdict verdict;
static walk_lists lists;

static void walk_keep(uint32_t rule, const char *words, const char *more) {
    walk_finding *finding;
    char whole[WALK_WORDS] = "";
    (void)snprintf(whole, sizeof whole, "%s%.250s", words, more);
    for (uint32_t index = 0; index < verdict.count; index++) {
        if (verdict.found[index].rule == rule && strcmp(verdict.found[index].words, whole) == 0) return;
    }
    if (verdict.count >= WALK_FOUND) return;
    finding = &verdict.found[verdict.count++];
    finding->rule = rule;
    memcpy(finding->words, whole, sizeof whole);
    memcpy(finding->trail, walk_now()->trail, sizeof finding->trail);
}

static void walk_keep_played(void) {
    const walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->finding_count; index++) walk_keep(world->findings[index].rule, "", world->findings[index].words);
}

static bool walk_says(const char *row, const char *words) {
    return strstr(row, words) != NULL;
}

static void walk_copy_word(const char *from, char *word, size_t room) {
    size_t length = strspn(from, "abcdefghijklmnopqrstuvwxyz_0123456789");
    if (length >= room) length = room - 1u;
    memcpy(word, from, length);
    word[length] = '\0';
}

static bool walk_has_step(const walk_step *step) {
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *other = &lists.steps[index];
        if (strcmp(other->name, step->name) == 0 && strcmp(other->pub_id, step->pub_id) == 0 && other->is_alert == step->is_alert) return true;
    }
    return false;
}

static void walk_add_step(const char *name, const char *row, uint8_t is_alert, uint8_t is_first) {
    static walk_step step;
    const char *pub_id = strstr(row, "action=resolve pub_id=");
    memset(&step, 0, sizeof step);
    walk_copy_word(name, step.name, sizeof step.name);
    if (pub_id != NULL) walk_copy_word(pub_id + strlen("action=resolve pub_id="), step.pub_id, sizeof step.pub_id);
    else if (strncmp(row, "pub ", 4) == 0) walk_copy_word(row + 4, step.pub_id, sizeof step.pub_id);
    (void)snprintf(step.row, sizeof step.row, "%s", row);
    step.is_alert = is_alert;
    step.is_first = is_first;
    if (!walk_has_step(&step) && lists.count < WALK_STEPS) lists.steps[lists.count++] = step;
}

static bool walk_is_an_act(const char *name) {
    static const char *const ACTS[] = {"approve", "edit", "schedule", "resolve", "withdraw", "reject"};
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
}

static void walk_read_row(const char *line, size_t length, uint8_t is_alert) {
    static char row[WALK_ROW];
    const char *action;
    if (length >= sizeof row) length = sizeof row - 1u;
    memcpy(row, line, length);
    row[length] = '\0';
    action = strstr(row, " action=");
    if (action != NULL && walk_is_the_neighbour(row)) lists.neighbours += 1u;
    if (action == NULL || walk_is_the_neighbour(row) || walk_says(row, "kind=week_batch_incomplete")) return;
    walk_read_action(row, action + 8, is_alert);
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
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    walk_read_nothing_to_do(is_alert != 0 ? "alerts: " : "waiting: ");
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
    return walk_is_an_act(step->name) || (strcmp(step->name, "show") == 0 && walk_says(step->row, "by hand") && walk_called_act(step->row) == NULL);
}

static const walk_step *walk_first_act(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        if (lists.steps[index].is_alert != 0 && walk_names_an_act(&lists.steps[index])) return &lists.steps[index];
    }
    return NULL;
}

static bool walk_somebody_is_asked(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *step = &lists.steps[index];
        if (walk_names_an_act(step) || (step->is_alert == 0 && strcmp(step->name, "show") == 0)) return true;
    }
    return false;
}

static bool walk_is_wanted(const walk_world *world) {
    return world->is_withdrawn == 0 && world->is_rejected == 0 && world->status == WALK_PUBLISHED && !walk_event_is_over();
}

static const char *walk_old_words(const walk_world *world) {
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (!walk_is_own(&world->messages[index])) continue;
        if (world->messages[index].text != world->wanted_text) return "the text online is not the newest";
        if (world->messages[index].version != world->version) return "an old title or start is online";
    }
    return NULL;
}

static bool walk_came_too_late(const walk_world *world) {
    if (walk_has_no_event() || walk_clock() < world->start_utc) return false;
    return lists.count > 0 || world->is_unapproved != 0 || world->is_approved_late != 0 || walk_is_in_a_week();
}

static const char *walk_wrong_online(const walk_world *world) {
    const bool is_unwanted = world->is_withdrawn != 0 || world->status == WALK_CANCELLED || world->status == WALK_REMOVED;
    if (walk_online() > 1u) return "two messages are online";
    if (is_unwanted) return "it should be gone and is online";
    if (world->status == WALK_HIDDEN) return "it is online and its event is hidden";
    return walk_is_wanted(world) ? walk_old_words(world) : NULL;
}

static const char *walk_lost_post(const walk_world *world) {
    if (world->is_told != 0) return NULL;
    if (walk_answer_is_lost()) return "the channel's answer is lost";
    if (walk_online() > 0) return walk_wrong_online(world);
    return walk_is_wanted(world) && !walk_came_too_late(world) ? "it is wanted and not online" : NULL;
}

static void walk_judge_end(ctest_t *test, const char *when) {
    static char words[WALK_WORDS];
    const char *lost = walk_lost_post(walk_now());
    if (lost != NULL && lists.looks == 0 && !walk_somebody_is_asked()) {
        (void)snprintf(words, sizeof words, "%s: ", when);
        walk_keep(WALK_RULE_LOST_POST, words, lost);
    }
    if (walk_week_is_left_behind() && lists.neighbours == 0) walk_keep(WALK_RULE_LOST_POST, when, ": the week's other post is approved and not sent");
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    walk_read_nothing_to_do("show: ");
    if (walk_shown_text(approval_kit_reply()) != walk_now()->draft_text) {
        walk_keep(WALK_RULE_LOST_POST, when, ": show has another text than the one written last");
    }
}

static uint32_t walk_number_in(const char *row) {
    const char *found = strstr(row, "message=");
    return found == NULL ? 0 : (uint32_t)strtoul(found + strlen("message="), NULL, 10);
}

static bool walk_is_there(const walk_step *step) {
    const walk_call *lost = walk_open_loss(step->pub_id);
    if (walk_says(step->row, "may be this post")) return lost != NULL ? lost->was_done != 0 : walk_online() > 0;
    if (walk_says(step->row, "not_online") && !walk_says(step->row, "\"online\"")) return false;
    if (walk_says(step->row, "outcome \"online\"") && walk_says(step->row, "by hand")) return true;
    return lost != NULL ? lost->was_done != 0 : walk_online() > 0;
}

static void walk_look_at_the_channel(const walk_step *step, bool is_there) {
    if (!walk_says(step->row, "by hand")) return;
    if (is_there) walk_correct_by_hand();
    else walk_delete_by_hand(walk_number_in(step->row));
}

static void walk_let_simple_look(void) {
    walk_world *world = walk_now();
    if (world->channel == WALK_TELEGRAM || world->waited_for == world->lost_count) return;
    world->waited_for = world->lost_count;
    for (uint32_t look = 0; look < WALK_HALF_HOUR_LOOKS && walk_now()->call.is_open == 0; look++) walk_pass(WALK_LOOK_S);
}

static bool walk_resolve_as_told(ctest_t *test, const walk_step *step) {
    char args[96];
    if (approval_kit_says("it is known")) return true;
    if (!approval_kit_says("delete it there by hand") || !approval_kit_says("outcome \"not_online\"")) return false;
    if (walk_own_number() != 0) walk_delete_by_hand(walk_own_number());
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"not_online\"}", step->pub_id);
    walk_now()->is_told = 1;
    return approval_kit_tool(test, POSTING_TOOL_RESOLVE, args);
}

static bool walk_resolve_known(ctest_t *test, const walk_step *step, const char *args) {
    if (approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) return true;
    if (approval_kit_says("Simple is still looking")) {
        walk_let_simple_look();
        if (approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) return true;
        return walk_resolve_as_told(test, step);
    }
    return !approval_kit_says("it is known") && walk_resolve_as_told(test, step);
}

static bool walk_resolve(ctest_t *test, const walk_step *step) {
    static char args[160];
    char number[64] = "";
    char name[32];
    walk_call *lost = walk_open_loss(step->pub_id);
    const bool is_there = walk_is_there(step);
    walk_look_at_the_channel(step, is_there);
    if (lost != NULL && lost->method == WALK_SEND && is_there) {
        walk_name_message(name, sizeof name, walk_own_number());
        (void)snprintf(number, sizeof number, ",\"message\":\"%s\"", name);
    }
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"%s}", step->pub_id, is_there ? "online" : "not_online", number);
    if (!walk_resolve_known(test, step, args)) return false;
    if (lost == NULL) return true;
    lost->is_open = 0;
    if (!is_there) walk_now()->is_told = 1;
    return true;
}

static void walk_do_by_hand(const walk_step *step) {
    if (!walk_says(step->row, "by hand")) return;
    if (walk_says(step->row, "delete") || walk_says(step->row, "remove")) walk_delete_by_hand(walk_number_in(step->row));
    else walk_correct_by_hand();
}

static bool walk_approve_as_told(ctest_t *test, const walk_step *step) {
    if (!walk_act(test, 'a')) return false;
    if (walk_says(step->row, "change the message there by hand")) walk_correct_by_hand();
    return true;
}

static bool walk_take(ctest_t *test, const walk_step *step) {
    const size_t used = strlen(walk_now()->trail);
    (void)snprintf(walk_now()->trail + used, sizeof walk_now()->trail - used, "%s%s", used > 0 ? " " : "", step->name);
    if (strcmp(step->name, "reject") == 0) return walk_act(test, 'r');
    if (strcmp(step->name, "approve") == 0) return walk_approve_as_told(test, step);
    if (strcmp(step->name, "edit") == 0) return walk_act(test, 'e');
    if (strcmp(step->name, "schedule") == 0) return walk_act(test, 'p');
    if (strcmp(step->name, "resolve") == 0) return walk_resolve(test, step);
    walk_do_by_hand(step);
    return strcmp(step->name, "show") == 0 || walk_act(test, 'w');
}

static void walk_settle(ctest_t *test) {
    if (walk_now()->call.is_open == 0) (void)walk_week_goes_out(test);
    for (uint32_t round = 0; round < 4u; round++) {
        walk_let_simple_look();
        walk_run();
        if (!walk_answer_call(test, WALK_OK)) return;
    }
}

static void walk_judge_rows_left(const char *first) {
    static char words[WALK_WORDS];
    (void)snprintf(words, sizeof words, "a row stays after %s: ", first);
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *step = &lists.steps[index];
        if (step->is_alert == 0 || walk_says(step->row, "the event has begun, nothing to do") ||
            walk_says(step->row, "publish the event in the calendar first")) continue;
        walk_keep(WALK_RULE_NO_END, words, step->row);
    }
}

static bool walk_only_a_person_can_delete(void) {
    const walk_world *world = walk_now();
    if ((world->flags & EDITORIAL_CHAN_CAN_DELETE) != 0) return false;
    for (uint32_t index = 0; index < world->message_count; index++) {
        const walk_message *message = &world->messages[index];
        if (message->is_online != 0 && message->is_taken_back != 0 && walk_is_own(message)) return true;
    }
    return false;
}

static bool walk_is_fair_to_withdraw(const char *row) {
    if (!walk_is_wanted(walk_now())) return true;
    if (walk_says(row, "by hand") && (walk_now()->deletions > 0 || walk_only_a_person_can_delete())) return true;
    return walk_says(row, "edit") && (walk_online() == 0 || walk_old_words(walk_now()) != NULL);
}

static void walk_judge_advice(const walk_step *step) {
    if (walk_now()->deletions == 0 && walk_says(step->row, "answer to a deletion")) {
        walk_keep(WALK_RULE_LOST_POST, "a row speaks of a deletion that was never asked: ", step->row);
    }
    if (step->is_alert == 0 || step->is_first == 0 || strcmp(step->name, "withdraw") != 0) return;
    if (walk_is_fair_to_withdraw(step->row)) return;
    walk_keep(WALK_RULE_LOST_POST, "a wanted post is to be withdrawn: ", step->row);
}

static void walk_judge_every_advice(void) {
    for (uint32_t index = 0; index < lists.count; index++) walk_judge_advice(&lists.steps[index]);
}

static void walk_follow(ctest_t *test, const char *first) {
    static walk_step step;
    static char words[WALK_WORDS];
    for (uint32_t round = 0; round < WALK_ROUNDS; round++) {
        const walk_step *next;
        walk_settle(test);
        walk_read_lists(test);
        walk_judge_every_advice();
        next = walk_first_act();
        if (next == NULL) {
            walk_judge_rows_left(first);
            (void)snprintf(words, sizeof words, "after %s and the steps that follow", first);
            walk_judge_end(test, words);
            return;
        }
        step = *next;
        if (walk_take(test, &step)) continue;
        (void)snprintf(words, sizeof words, "after %s, %s is refused: %.80s; its row: ", first, step.name, approval_kit_reply());
        walk_keep(WALK_RULE_NAMED_STEP, words, step.row);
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

static bool walk_tells_how_to_end(void) {
    for (uint32_t index = 0; index < lists.count; index++) {
        const walk_step *step = &lists.steps[index];
        if (step->is_alert == 0) continue;
        if (strcmp(step->name, "withdraw") == 0 || strcmp(step->name, "resolve") == 0 || walk_says(step->row, "by hand")) return true;
    }
    return lists.looks > 0;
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

static void walk_try_withdraw(ctest_t *test, const char *story, bool is_settled) {
    static char reply[WALK_WORDS];
    if (!walk_play(test, story)) return;
    if (is_settled) walk_settle(test);
    if (walk_online() == 0 || walk_now()->is_withdrawn != 0 || !walk_number_is_known()) return;
    if (walk_act(test, 'w')) {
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

static void walk_judge_the_week(ctest_t *test) {
    const walk_world *world = walk_now();
    const walk_message *message = &world->messages[0];
    if (!walk_is_in_a_week() || world->message_count != 1u || message->is_online == 0 || message->may_go != 0) return;
    if ((world->flags & EDITORIAL_CHAN_CAN_EDIT) == 0) return;
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    if (!approval_kit_says("state=held")) return;
    walk_keep(WALK_RULE_LOST_POST, "the post is live, and the week still holds back ",
              world->neighbour_state == WALK_NEIGHBOUR_APPROVED ? "its other post" : "the correction");
}

const walk_verdict *walk_judge(ctest_t *test, const char *story) {
    memset(&verdict, 0, sizeof verdict);
    if (!walk_play(test, story)) return &verdict;
    verdict.is_played = 1;
    walk_keep_played();
    walk_judge_the_week(test);
    walk_read_lists(test);
    (void)walk_post_tool(test, POSTING_TOOL_SHOW, "");
    walk_read_nothing_to_do("show: ");
    walk_try_steps(test, story);
    walk_try_withdraw(test, story, false);
    walk_try_withdraw(test, story, true);
    if (!walk_play(test, story)) return &verdict;
    walk_settle(test);
    walk_keep_played();
    walk_read_lists(test);
    walk_judge_every_advice();
    walk_judge_end(test, "at the end");
    return &verdict;
}
