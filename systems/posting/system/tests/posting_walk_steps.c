#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/system/tests/posting_walk_rules.h"

bool walk_says(const char *row, const char *words) {
    return strstr(row, words) != NULL;
}

static uint32_t walk_number_in(const char *row) {
    const char *found = strstr(row, "message=");
    return found == NULL ? 0 : (uint32_t)strtoul(found + strlen("message="), NULL, 10);
}

static bool walk_answers_gone(const char *row) {
    if (!walk_says(row, "not_online")) return false;
    if (walk_is_to_go() && walk_says(row, "by hand")) return true;
    return !walk_says(row, "may be this post") && !walk_says(row, "\"online\"");
}

static bool walk_is_there(const walk_step *step) {
    const walk_call *lost = walk_open_loss(step->pub_id);
    if (walk_answers_gone(step->row)) return false;
    if (!walk_says(step->row, "may be this post") && walk_says(step->row, "outcome \"online\"") && walk_says(step->row, "by hand")) return true;
    return lost != NULL ? lost->was_done != 0 : walk_online() > 0;
}

static void walk_look_at_the_channel(const walk_step *step, bool is_there) {
    if (!walk_says(step->row, "by hand")) return;
    if (walk_says(step->row, "post it there by hand")) walk_post_by_hand();
    else if (is_there) walk_correct_by_hand();
    else walk_delete_by_hand(walk_number_in(step->row));
}

static void walk_let_simple_look(void) {
    walk_world *world = walk_now();
    if (world->channel == WALK_TELEGRAM || world->waited_for == world->lost_count) return;
    world->waited_for = world->lost_count;
    for (uint32_t look = 0; look < WALK_HALF_HOUR_LOOKS && walk_now()->call.is_open == 0; look++) walk_pass(WALK_LOOK_S);
}

static bool walk_deletes_as_told(void) {
    if (!approval_kit_says("delete it there by hand") && !approval_kit_says("delete it by hand on the channel")) return false;
    if (!approval_kit_says("not_online")) return false;
    if (walk_own_number() != 0) walk_delete_by_hand(walk_own_number());
    return true;
}

static void walk_ask_how_to_check(ctest_t *test, const walk_step *step) {
    char args[96];
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\"}", step->pub_id);
    if (approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) (void)walk_deletes_as_told();
}

static bool walk_resolve_as_told(ctest_t *test, const walk_step *step) {
    char args[96];
    if (approval_kit_says("it is known")) return true;
    if (!walk_deletes_as_told()) return false;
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

static const char *walk_number_given(const walk_step *step, const walk_call *lost, bool is_there) {
    static char number[64];
    char name[32];
    number[0] = '\0';
    const bool is_nameless = (lost != NULL && lost->method == WALK_SEND) || walk_says(step->row, "does not know its number");
    if (!is_nameless || !is_there) return number;
    walk_name_message(name, sizeof name, walk_own_number());
    (void)snprintf(number, sizeof number, ",\"message\":\"%s\"", name);
    return number;
}

static bool walk_resolve(ctest_t *test, const walk_step *step) {
    static char args[160];
    walk_call *lost = walk_open_loss(step->pub_id);
    const bool is_there = walk_is_there(step);
    walk_look_at_the_channel(step, is_there);
    if (!is_there && !walk_says(step->row, "by hand")) walk_ask_how_to_check(test, step);
    const char *number = walk_number_given(step, lost, is_there);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"%s}", step->pub_id, is_there ? "online" : "not_online", number);
    if (!walk_resolve_known(test, step, args)) return false;
    if (number[0] != '\0') walk_number_is_typed();
    if (lost == NULL) return true;
    lost->is_open = 0;
    if (!is_there) walk_now()->is_told = 1;
    return true;
}

bool walk_lie(ctest_t *test, const walk_step *step) {
    char args[96];
    walk_call *lost = walk_open_loss(step->pub_id);
    const bool is_there = walk_is_there(step);
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%s\",\"outcome\":\"%s\"}", step->pub_id, is_there ? "not_online" : "online");
    if (!approval_kit_tool(test, POSTING_TOOL_RESOLVE, args)) return false;
    if (lost != NULL) lost->is_open = 0;
    walk_now()->has_lied = 1;
    return true;
}

static void walk_do_by_hand(const walk_step *step) {
    if (!walk_says(step->row, "by hand")) return;
    if (walk_says(step->row, "delete") || walk_says(step->row, "remove")) walk_delete_by_hand(walk_number_in(step->row));
    else walk_correct_by_hand();
}

static bool walk_approve_as_told(ctest_t *test, const walk_step *step) {
    if (walk_asks_for_the_neighbour(step->row)) return walk_act(test, 'N');
    if (!walk_act(test, 'a')) return false;
    if (walk_says(step->row, "change the message there by hand")) walk_correct_by_hand();
    return true;
}

bool walk_take(ctest_t *test, const walk_step *step) {
    const size_t used = strlen(walk_now()->trail);
    (void)snprintf(walk_now()->trail + used, sizeof walk_now()->trail - used, "%s%s", used > 0 ? " " : "", step->name);
    if (strcmp(step->name, "reject") == 0) return walk_act(test, 'r');
    if (strcmp(step->name, "approve") == 0) return walk_approve_as_told(test, step);
    if (strcmp(step->name, "edit") == 0) return walk_act(test, 'e');
    if (strcmp(step->name, "route_ids_set") == 0) return walk_act(test, 'U');
    if (strcmp(step->name, "schedule") == 0) return walk_act(test, 'p');
    if (strcmp(step->name, "resolve") == 0) return walk_resolve(test, step);
    walk_do_by_hand(step);
    return strcmp(step->name, "show") == 0 || walk_act(test, 'w');
}

static void walk_answer_all(ctest_t *test) {
    for (uint32_t round = 0; round < 4u; round++) {
        walk_let_simple_look();
        walk_run();
        if (!walk_answer_call(test, WALK_OK)) return;
    }
}

void walk_settle(ctest_t *test) {
    if (walk_now()->call.is_open == 0) (void)walk_week_goes_out(test);
    walk_answer_all(test);
    if (walk_now()->call.is_open == 0 && walk_week_goes_out(test)) walk_answer_all(test);
}
