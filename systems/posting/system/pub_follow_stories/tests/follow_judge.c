#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"

#include <string.h>

#include "systems/posting/system/tests/posting_kit_checks.h"

static bool is_approved(const follow_text *text) {
    const follow_world *world = follow_now();
    if (world->has_approval == FOLLOW_NOT_APPROVED || !follow_same_text(text, &world->approved)) return false;
    return world->has_approval == FOLLOW_APPROVED || world->is_by_hand == 0;
}

static void judge_words(const follow_call *call) {
    const follow_world *world = follow_now();
    if (!is_approved(&call->carries)) {
        follow_break(FOLLOW_RULE_SENT_UNAPPROVED, "a text leaves that nobody approved");
    } else if (world->is_withdrawn != 0) {
        follow_break(FOLLOW_RULE_SENT_UNAPPROVED, "a text of a withdrawn post leaves");
    }
}

static void judge_edit(const follow_call *call, follow_message *message) {
    judge_words(call);
    message->is_wished_gone = follow_now()->is_withdrawn;
}

static bool stands_in_the_way(const follow_message *message) {
    return message->is_online != 0;
}

static void judge_send(const follow_call *call) {
    const follow_world *world = follow_now();
    judge_words(call);
    if (call->carries.place != world->approved.place) follow_break(FOLLOW_RULE_SENT_UNAPPROVED, "a post leaves to a place that nobody approved");
    if (world->status == FOLLOW_EVENT_HIDDEN) follow_break(FOLLOW_RULE_UNTOLD_HIDING, "a post of a hidden event leaves");
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (stands_in_the_way(&world->messages[index])) follow_break(FOLLOW_RULE_ONLINE_TWICE, "a second post leaves while one is online");
    }
}

static bool may_be_touched(const follow_call *call, const follow_message *message) {
    const follow_world *world = follow_now();
    const uint16_t flag = call->operation == CHANNELS_OP_EDIT ? EDITORIAL_CHAN_CAN_EDIT : EDITORIAL_CHAN_CAN_DELETE;
    if (message == NULL || message->is_number_typed != 0) return false;
    return (call->rights & flag) != 0 && message->shows.place == world->place;
}

static void judge_delete(const follow_call *call, follow_message *message) {
    const follow_world *world = follow_now();
    if (message->is_wished_gone == 0) follow_break(FOLLOW_RULE_TOUCHED_FOREIGN, "a message is deleted that nobody took back");
    if (message->last_delete > world->withdrawn_at) follow_break(FOLLOW_RULE_ASKED_TWICE, "one withdrawal deletes a message twice");
    message->last_delete = call->left_at;
}

void follow_judge_leaving(const follow_call *call) {
    follow_message *message = follow_message_of(call->number);
    if (call->is_by_hand != 0) follow_break(FOLLOW_RULE_TOUCHED_FOREIGN, "a call leaves a channel that is worked by hand");
    if (call->operation == CHANNELS_OP_SEND) {
        judge_send(call);
        return;
    }
    if (!may_be_touched(call, message)) {
        follow_break(FOLLOW_RULE_TOUCHED_FOREIGN, "a message is touched that is not for Simple to touch");
        return;
    }
    if (call->operation == CHANNELS_OP_EDIT) judge_edit(call, message);
    else judge_delete(call, message);
}

static bool answer_names_a_message(void) {
    const follow_world *world = follow_now();
    for (uint32_t index = 0; index < world->call_count; index++) {
        if (approval_kit_says(world->calls[index].pub)) return true;
    }
    return false;
}

static bool answer_names_the_post(void) {
    const char *post = follow_now()->post;
    return (post[0] != '\0' && approval_kit_says(post)) || answer_names_a_message();
}

typedef struct follow_worry {
    follow_rule rule;
    const char *how;
} follow_worry;

static follow_worry worry_of_message(const follow_message *message) {
    const follow_world *world = follow_now();
    if (world->is_withdrawn != 0) return (follow_worry){FOLLOW_RULE_UNTOLD_WITHDRAWAL, "a message of a withdrawn post is online and nobody knows"};
    if (world->status == FOLLOW_EVENT_HIDDEN) return (follow_worry){FOLLOW_RULE_UNTOLD_HIDING, "a message of a hidden event is online and nobody knows"};
    if (world->status == FOLLOW_EVENT_PUBLISHED && message->shows.night != world->nights && world->declined != world->nights) {
        return (follow_worry){FOLLOW_RULE_UNTOLD_CHANGE, "a message shows an old event and nobody knows"};
    }
    return (follow_worry){FOLLOW_RULE_NONE, NULL};
}

static follow_worry worry_of_newest(const follow_message *newest) {
    const follow_world *world = follow_now();
    const bool is_wanted = world->has_approval == FOLLOW_APPROVED && world->is_withdrawn == 0 && world->approved.place == world->place;
    if (!is_wanted || world->status != FOLLOW_EVENT_PUBLISHED) return (follow_worry){FOLLOW_RULE_NONE, NULL};
    if (newest != NULL && follow_same_text(&newest->shows, &world->approved)) return (follow_worry){FOLLOW_RULE_NONE, NULL};
    return (follow_worry){FOLLOW_RULE_APPROVED_BUT_OLD, "an approved text is not online and nobody knows"};
}

static follow_worry worry_of_world(void) {
    const follow_world *world = follow_now();
    const follow_message *newest = NULL;
    follow_worry worry = {FOLLOW_RULE_NONE, NULL};
    uint32_t online = 0;
    for (uint32_t index = 0; index < world->message_count; index++) {
        const follow_message *message = &world->messages[index];
        if (message->is_online != 0 || message->has_vanished != 0) newest = message;
        if (message->is_online == 0) continue;
        online++;
        if (worry.rule == FOLLOW_RULE_NONE) worry = worry_of_message(message);
    }
    if (worry.rule != FOLLOW_RULE_NONE) return worry;
    if (online > 1u) return (follow_worry){FOLLOW_RULE_ONLINE_TWICE, "two messages of a post are online and nobody knows"};
    return worry_of_newest(newest);
}

static bool is_known_gone(uint32_t number) {
    const follow_world *world = follow_now();
    const follow_message *message = follow_message_of(number);
    if (message == NULL || message->is_online != 0 || message->has_vanished != 0) return false;
    for (uint32_t index = 0; index < world->call_count; index++) {
        const follow_call *call = &world->calls[index];
        if (call->number == number && call->end == FOLLOW_END_LOST && call->is_settled == 0) return false;
    }
    return true;
}

static bool any_is_known_gone(void) {
    const follow_world *world = follow_now();
    for (uint32_t index = 0; index < world->call_count; index++) {
        if (is_known_gone(world->calls[index].number)) return true;
    }
    return false;
}

static bool is_told_by(uint16_t tool) {
    const follow_world *world = follow_now();
    posting_kit_true(world->test, approval_kit_tool(world->test, tool, "{}"), __LINE__);
    for (uint32_t index = 0; index < world->call_count; index++) {
        const follow_call *call = &world->calls[index];
        if (is_known_gone(call->number) && approval_kit_says(call->pub)) follow_break(FOLLOW_RULE_ASKED_FOR_NOTHING, "a row asks for a message that is gone");
    }
    return answer_names_the_post();
}

static void judge_taken_down(void) {
    const follow_world *world = follow_now();
    for (uint32_t index = 0; index < world->message_count; index++) {
        const follow_message *message = &world->messages[index];
        if (world->is_withdrawn == 0 || message->due_down_since == 0 || message->is_online == 0) continue;
        if (message->last_delete >= message->due_down_since) continue;
        follow_break(FOLLOW_RULE_NOT_TAKEN_DOWN, "a withdrawn message could be deleted and nobody asked for it");
    }
}

void follow_judge_rest(void) {
    const follow_world *world = follow_now();
    const bool is_gone = any_is_known_gone();
    const follow_worry worry = worry_of_world();
    bool is_told;
    if (world->broken != FOLLOW_RULE_NONE) return;
    judge_taken_down();
    if (!is_gone && worry.rule == FOLLOW_RULE_NONE) return;
    is_told = is_told_by(POSTING_TOOL_ALERTS);
    if (is_gone || !is_told) is_told = is_told_by(POSTING_TOOL_WAITING) || is_told;
    if (!is_told && worry.rule != FOLLOW_RULE_NONE) follow_break(worry.rule, worry.how);
}

void follow_judge_pause(void) {
    const follow_world *world = follow_now();
    if (world->broken != FOLLOW_RULE_NONE || world->is_off != 0 || world->is_by_hand != 0) return;
    if (follow_call_out() == NULL && follow_is_quiet()) follow_judge_rest();
}
