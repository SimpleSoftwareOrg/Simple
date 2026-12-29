#include <string.h>

#include "systems/posting/system/walks/tests/posting_walk_rules.h"

void walk_take_back(void) {
    walk_world *world = walk_now();
    walk_all_may_go();
    world->call.is_taken_back = 1;
    for (uint32_t index = 0; index < world->message_count; index++) world->messages[index].is_taken_back = 1;
    world->is_withdrawn = 1;
    world->is_unapproved = 0;
    world->is_told = 0;
}

static void walk_keep_what_is_live(void) {
    walk_world *world = walk_now();
    world->call.is_taken_back = 0;
    world->call.may_go = 0;
    for (uint32_t index = 0; index < world->message_count; index++) {
        world->messages[index].is_taken_back = 0;
        world->messages[index].may_go = 0;
    }
}

static void walk_remember_the_yes_before(uint32_t text) {
    walk_world *world = walk_now();
    if (text == world->approved_text) return;
    world->has_yes_before = 1;
    world->text_before = world->approved_text;
    world->version_before = world->approved_version;
    world->agreed_version_before = world->agreed_version;
    world->place_before = world->approved_place;
}

static bool walk_may_be_the_text_online(uint32_t text) {
    const walk_world *world = walk_now();
    if (world->call.is_open != 0 && world->call.text == text) return true;
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (walk_is_own(&world->messages[index]) && world->messages[index].text == text) return true;
    }
    return false;
}

void walk_give_up_what_waits(void) {
    walk_world *world = walk_now();
    if (world->has_yes_before == 0) return;
    if (walk_online() == 0 || walk_may_be_the_text_online(world->approved_text)) return;
    world->approved_text = world->text_before;
    world->approved_version = world->version_before;
    world->agreed_version = world->agreed_version_before;
    world->approved_place = world->place_before;
    world->has_yes_before = 0;
}

void walk_approved_as_shown(void) {
    walk_world *world = walk_now();
    walk_remember_the_yes_before(walk_shown_text(world->shown));
    world->approved_version = world->shown_version;
    world->agreed_version = world->week_version;
    world->approved_place = world->shown_place;
    world->approved_text = walk_shown_text(world->shown);
    world->is_unapproved = 0;
    world->is_approved_late = walk_clock() >= world->start_utc ? 1 : 0;
    world->is_withdrawn = 0;
    world->is_rejected = 0;
    world->is_told = 0;
    if (strstr(world->shown, "\nplace: changes the post that is live") != NULL) walk_keep_what_is_live();
}

static bool walk_may_be_online(void) {
    return walk_now()->status == WALK_PUBLISHED && !walk_event_is_over();
}

bool walk_is_wanted(void) {
    const walk_world *world = walk_now();
    if (world->is_withdrawn != 0 || !walk_may_be_online()) return false;
    return walk_online() > 0 || (world->draft_text == world->approved_text && world->is_rejected == 0 && walk_is_approved_for_here());
}

bool walk_waits_for_approval(void) {
    const walk_world *world = walk_now();
    const bool is_for_elsewhere = walk_online() == 0 && world->is_withdrawn == 0 && world->is_rejected == 0 && !walk_is_approved_for_here();
    return (world->is_unapproved != 0 || is_for_elsewhere) && walk_may_be_online();
}

bool walk_is_to_go(void) {
    const walk_world *world = walk_now();
    const bool is_for_all = world->status == WALK_CANCELLED || world->status == WALK_REMOVED;
    for (uint32_t index = 0; index < world->message_count; index++) {
        const walk_message *message = &world->messages[index];
        if (walk_is_own(message) && message->is_online != 0 && (is_for_all || message->is_taken_back != 0)) return true;
    }
    return false;
}

void walk_number_is_typed(void) {
    walk_world *world = walk_now();
    const uint32_t number = walk_own_number();
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (world->messages[index].number == number) world->messages[index].is_number_typed = 1;
    }
}

static bool walk_is_typed_and_to_go(void) {
    const walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->message_count; index++) {
        const walk_message *message = &world->messages[index];
        if (walk_is_own(message) && message->is_taken_back != 0 && message->is_number_typed != 0) return true;
    }
    return false;
}

bool walk_by_hand_is_fair(void) {
    const walk_world *world = walk_now();
    return walk_is_to_go() && (world->deletions > 0 || walk_is_typed_and_to_go() || (world->flags & EDITORIAL_CHAN_CAN_DELETE) == 0);
}

const char *walk_old_words(void) {
    const walk_world *world = walk_now();
    for (uint32_t index = 0; index < world->message_count; index++) {
        const walk_message *message = &world->messages[index];
        if (!walk_is_own(message)) continue;
        if (message->text != world->approved_text) return "the text online is not the approved one";
        if (message->version != world->version && world->is_rejected == 0) return "an old title or start is online";
    }
    return NULL;
}

void walk_judge_words_sent(const walk_call *call, const walk_message *message) {
    if (call->method != WALK_SEND && call->method != WALK_EDIT) return;
    if (call->method == WALK_SEND && walk_now()->is_withdrawn != 0) walk_note(WALK_RULE_WITHDRAW, "a withdrawn post is sent", "");
    if (call->text != walk_now()->approved_text) walk_note(WALK_RULE_SHOWN, "a text goes out that is not the approved one", "");
    if (walk_now()->agreed_version != walk_now()->week_version) {
        walk_note(WALK_RULE_SHOWN, "a text goes out although an event that it follows changed after the yes", "");
    }
    if (call->method != WALK_EDIT || message == NULL || message->is_taken_back == 0) return;
    walk_note(WALK_RULE_WITHDRAW, "a withdrawn post is changed, and no sheet said so", "");
}

bool walk_is_fair_to_withdraw(const char *row) {
    const bool can_edit = (walk_now()->flags & EDITORIAL_CHAN_CAN_EDIT) != 0;
    if (!walk_is_wanted() || (walk_says(row, "if its text is right") && !can_edit && walk_online() > 0)) return true;
    if (walk_says(row, "by hand") && walk_by_hand_is_fair()) return true;
    if (walk_names_its_quiet_day(row)) return true;
    return walk_says(row, "edit") && (walk_online() == 0 || walk_old_words() != NULL);
}

bool walk_asks_to_remove_a_wanted_post(const char *row) {
    static const char *const REMOVES[] = {"remove it by hand", "delete it there by hand", "delete it by hand", "delete the message there by hand"};
    if (walk_online() == 0 || !walk_is_wanted() || walk_is_to_go()) return false;
    if (walk_says(row, "correct the text there by hand") || walk_says(row, "change the message there by hand")) return false;
    for (size_t index = 0; index < sizeof REMOVES / sizeof REMOVES[0]; index++) {
        if (walk_says(row, REMOVES[index])) return true;
    }
    return false;
}

const char *walk_what_to_do(const char *row) {
    const char *found = strstr(row, " do=");
    return found == NULL ? row : found + 1;
}

bool walk_notice_lasts(const char *row) {
    if (walk_says(row, "this notice stays until the event is over")) return true;
    return walk_says(row, "this row ends with its week");
}

static bool walk_notice_is_out_of_reach(const walk_message *message) {
    const walk_world *world = walk_now();
    if (!walk_is_own(message) || message->is_online == 0) return false;
    if (message->place != world->place || (world->flags & EDITORIAL_CHAN_CAN_EDIT) == 0 || world->is_by_hand != 0) return true;
    return walk_clock() >= world->start_utc && message->is_number_typed != 0;
}

static bool walk_ends_with_its_event(const walk_world *world) {
    if (walk_has_no_event() || walk_event_is_over() || world->is_withdrawn != 0) return false;
    return world->status == WALK_PUBLISHED || world->status == WALK_COMPLETED;
}

bool walk_may_leave_a_notice(void) {
    const walk_world *world = walk_now();
    if (!walk_ends_with_its_event(world)) return false;
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (walk_notice_is_out_of_reach(&world->messages[index])) return true;
    }
    return false;
}
