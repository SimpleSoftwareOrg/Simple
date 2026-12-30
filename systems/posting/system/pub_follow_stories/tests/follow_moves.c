#include "systems/posting/system/pub_follow_stories/tests/follow_moves.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/pub_follow_stories/tests/follow_world.h"
#include "systems/posting/system/tests/posting_kit_checks.h"

enum { MOVE_ARGS = 256, MOVE_DAY_S = 86400, MOVE_ROW = 1024, FOLLOW_SENT_S = 5, FOLLOW_SETTLED_S = 60 };

static const char move_step[] = "action=resolve pub_id=";

static bool ask(uint16_t tool, const char *more) {
    static char args[MOVE_ARGS];
    const follow_world *world = follow_now();
    bool is_taken;
    if (world->has_draft == 0) return false;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", world->post, more);
    is_taken = approval_kit_tool(world->test, tool, args);
    follow_tell(is_taken ? "taken" : approval_kit_reply(), tool, 0);
    follow_hear();
    return is_taken;
}

static void note_approval(const follow_text *shown) {
    follow_world *world = follow_now();
    world->approved = *shown;
    world->has_approval = FOLLOW_APPROVED;
    world->is_withdrawn = 0;
    if (!ask(POSTING_TOOL_SCHEDULE, ",\"at\":\"now\"")) follow_tell("not planned", 0, 0);
}

static void approve(void) {
    static const char label[] = "content_hash: ";
    follow_world *world = follow_now();
    char more[MOVE_ARGS];
    follow_text shown = world->draft;
    const char *found;
    if (!ask(POSTING_TOOL_SHOW, "")) return;
    found = strstr(approval_kit_reply(), label);
    if (found == NULL) return;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    if (shown.own != 0) shown.night = world->nights;
    shown.place = world->place;
    if (!ask(POSTING_TOOL_APPROVE, more)) return;
    note_approval(&shown);
}

static void edit(void) {
    follow_world *world = follow_now();
    char more[MOVE_ARGS];
    (void)snprintf(more, sizeof more, ",\"text\":\"Own %u\"", world->owns + 1u);
    if (!ask(POSTING_TOOL_EDIT, more)) return;
    world->owns++;
    world->has_approval = FOLLOW_NOT_APPROVED;
}

static void edit_and_approve(void) {
    const uint32_t before = follow_now()->owns;
    edit();
    if (follow_now()->owns != before) approve();
}

static void reject(void) {
    follow_world *world = follow_now();
    if (!ask(POSTING_TOOL_REJECT, ",\"note\":\"no\"")) return;
    world->has_approval = FOLLOW_NOT_APPROVED;
    world->declined = world->nights;
}

static void withdraw(void) {
    follow_world *world = follow_now();
    const uint32_t before = world->read_to;
    if (world->has_draft == 0) return;
    follow_wish_down(true);
    follow_take_back();
    if (!ask(POSTING_TOOL_WITHDRAW, "") && world->read_to == before) follow_tell("nothing to withdraw", 0, 0);
}

static bool is_to_go(const char *row) {
    return strstr(row, "by hand") != NULL && (strstr(row, "delete") != NULL || strstr(row, "remove") != NULL);
}

static bool is_there(const follow_call *call, const follow_message *message) {
    if (message == NULL || message->is_online == 0) return false;
    return call->operation == CHANNELS_OP_SEND || follow_same_text(&message->shows, &call->carries);
}

static void take_away_by_hand(follow_message *message) {
    if (message == NULL || message->is_online == 0) return;
    message->is_online = 0;
    message->has_vanished = 1;
}

static bool resolve_with(const follow_call *call, bool stands, const char *number) {
    static char args[MOVE_ARGS];
    const char *outcome = stands ? "online" : "not_online";
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"%.32s\",\"outcome\":\"%s\"%s}", call->pub, outcome, number);
    if (approval_kit_tool(follow_now()->test, POSTING_TOOL_RESOLVE, args)) return true;
    follow_tell(approval_kit_reply(), call->number, 0);
    return false;
}

static bool is_send_without_answer(const follow_call *call) {
    return call->operation == CHANNELS_OP_SEND && call->end == FOLLOW_END_LOST;
}

static void answer_for(follow_call *call, const char *row) {
    follow_message *message = follow_message_of(call->number);
    char number[32] = "";
    bool stands;
    if (is_to_go(row)) take_away_by_hand(message);
    stands = is_there(call, message);
    if (stands && is_send_without_answer(call)) {
        (void)snprintf(number, sizeof number, ",\"message\":\"%u\"", message->number);
    }
    if (resolve_with(call, stands, number)) {
        follow_tell(stands ? "resolved online" : "resolved not online", call->number, 0);
        if (number[0] != '\0') message->is_number_typed = 1;
        if (!stands && message != NULL && is_to_go(row)) message->has_vanished = 0;
        call->is_settled = 1;
    }
    follow_hear();
}

static bool resolve_from(uint16_t tool) {
    static char row[MOVE_ROW];
    const char *found;
    follow_call *call;
    if (!approval_kit_tool(follow_now()->test, tool, "{}")) return false;
    found = strstr(approval_kit_reply(), move_step);
    if (found == NULL) return false;
    while (found > approval_kit_reply() && found[-1] != '\n') found--;
    (void)snprintf(row, sizeof row, "%.*s", posting_kit_int(strcspn(found, "\n")), found);
    call = follow_call_of(strstr(row, move_step) + strlen(move_step));
    if (call == NULL || call->is_out != 0) return false;
    answer_for(call, row);
    return true;
}

static void resolve(void) {
    if (!resolve_from(POSTING_TOOL_ALERTS) && !resolve_from(POSTING_TOOL_WAITING)) follow_tell("nothing to answer", 0, 0);
}

static void rename_event(void) {
    follow_world *world = follow_now();
    char name[32];
    world->nights++;
    world->has_approval = FOLLOW_NOT_APPROVED;
    (void)snprintf(name, sizeof name, "Night %u", world->nights);
    approval_kit_name(world->test, name);
}

static void event_ends(void) {
    follow_wish_down(false);
    follow_take_back();
}

static void set_event(follow_event status) {
    follow_world *world = follow_now();
    if (world->status == status) return;
    world->status = status;
    if (status != FOLLOW_EVENT_PUBLISHED) world->has_approval = FOLLOW_NOT_APPROVED;
    if (status == FOLLOW_EVENT_CANCELLED && world->has_draft != 0) event_ends();
    approval_kit_event(world->test, POSTING_BENCH_START_UTC + 20 * MOVE_DAY_S, status & UINT8_MAX);
}

static void remove_event(void) {
    follow_world *world = follow_now();
    if (world->status == FOLLOW_EVENT_REMOVED) return;
    world->status = FOLLOW_EVENT_REMOVED;
    if (world->has_draft != 0) event_ends();
    approval_kit_remove_event(world->test);
}

static void answer(follow_end end, bool was_done) {
    follow_call *call = follow_call_out();
    if (call != NULL) follow_answer(call, end, was_done);
}

static void vanish(void) {
    follow_world *world = follow_now();
    follow_message *message = &world->messages[world->message_count > 0 ? world->message_count - 1u : 0];
    if (message->is_online == 0) return;
    message->is_online = 0;
    message->has_vanished = 1;
}

static void set_switch(uint8_t is_on) {
    follow_world *world = follow_now();
    if (world->is_by_hand != 0) return;
    world->is_off = is_on != 0 ? 0 : 1;
    posting_kit_i64(world->test, e2e_set_switch(approval_kit_bench(), FOLLOW_CHANNEL, is_on), EVSTEP_DONE, __LINE__);
}

static void work_by_hand(void) {
    follow_world *world = follow_now();
    world->is_by_hand = 1;
    world->is_off = 1;
    world->by_hand_at_s = approval_kit_bench()->tick_at_s;
    if (world->has_approval == FOLLOW_APPROVED) world->has_approval = FOLLOW_APPROVED_BEFORE_HAND;
    follow_set_channel(EDITORIAL_MODE_MANUAL, world->flags);
    approval_kit_mode(world->test, EDITORIAL_MODE_MANUAL);
}

static void back_to_api(void) {
    follow_world *world = follow_now();
    if (world->is_by_hand == 0) return;
    follow_set_channel(EDITORIAL_MODE_API, world->flags);
    approval_kit_mode(world->test, EDITORIAL_MODE_API);
    world->is_by_hand = 0;
    world->is_off = 0;
    if (world->has_approval == FOLLOW_APPROVED_BEFORE_HAND && approval_kit_bench()->tick_at_s != world->by_hand_at_s) world->has_approval = FOLLOW_NOT_APPROVED;
}

static void set_right(bool may_delete) {
    const follow_world *world = follow_now();
    const uint16_t flags = may_delete ? world->flags | EDITORIAL_CHAN_CAN_DELETE : world->flags & ~(uint32_t)EDITORIAL_CHAN_CAN_DELETE & UINT16_MAX;
    follow_set_channel(world->is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API, flags);
}

static void set_place(uint32_t place) {
    follow_world *world = follow_now();
    if (world->place == place) return;
    world->place = place;
    if (place != 0) approval_kit_move_place(world->test);
    else approval_kit_address(world->test, APPROVAL_KIT_BASE);
}

static void play_person(follow_move move) {
    if (move == FOLLOW_MOVE_APPROVE) approve();
    if (move == FOLLOW_MOVE_EDIT) edit();
    if (move == FOLLOW_MOVE_EDIT_AND_APPROVE) edit_and_approve();
    if (move == FOLLOW_MOVE_REJECT) reject();
    if (move == FOLLOW_MOVE_WITHDRAW) withdraw();
    if (move == FOLLOW_MOVE_RESOLVE) resolve();
}

static void play_event(follow_move move) {
    if (move == FOLLOW_MOVE_RENAME) rename_event();
    if (move == FOLLOW_MOVE_CANCEL) set_event(FOLLOW_EVENT_CANCELLED);
    if (move == FOLLOW_MOVE_HIDE) set_event(FOLLOW_EVENT_HIDDEN);
    if (move == FOLLOW_MOVE_PUBLISH) set_event(FOLLOW_EVENT_PUBLISHED);
    if (move == FOLLOW_MOVE_REMOVE) remove_event();
}

static void play_answer(follow_move move) {
    if (move == FOLLOW_MOVE_ANSWER_DONE) answer(FOLLOW_END_DONE, true);
    if (move == FOLLOW_MOVE_ANSWER_REFUSED) answer(FOLLOW_END_REFUSED, false);
    if (move == FOLLOW_MOVE_ANSWER_LOST_BUT_DONE) answer(FOLLOW_END_LOST, true);
    if (move == FOLLOW_MOVE_ANSWER_LOST) answer(FOLLOW_END_LOST, false);
    if (move == FOLLOW_MOVE_ANSWER_LIMITED) answer(FOLLOW_END_NOT_TAKEN, false);
    if (move == FOLLOW_MOVE_MESSAGE_VANISHES) vanish();
}

static void play_channel(follow_move move) {
    follow_let_messages_be();
    if (move == FOLLOW_MOVE_BY_HAND) work_by_hand();
    if (move == FOLLOW_MOVE_BACK_TO_API) back_to_api();
    if (move == FOLLOW_MOVE_CANNOT_DELETE) set_right(false);
    if (move == FOLLOW_MOVE_CAN_DELETE) set_right(true);
    if (move == FOLLOW_MOVE_OTHER_PLACE) set_place(1);
    if (move == FOLLOW_MOVE_USUAL_PLACE) set_place(0);
}

static void play_program(follow_move move) {
    if (move == FOLLOW_MOVE_SWITCH_OFF) set_switch(0);
    if (move == FOLLOW_MOVE_SWITCH_ON) set_switch(1);
    if (move == FOLLOW_MOVE_RESTART) follow_restart();
}

void follow_play(follow_move move) {
    if (follow_now()->broken != FOLLOW_RULE_NONE) return;
    follow_tell(follow_move_name(move), 0, 0);
    if (move <= FOLLOW_MOVE_RESOLVE) play_person(move);
    else if (move <= FOLLOW_MOVE_REMOVE) play_event(move);
    else if (move <= FOLLOW_MOVE_MESSAGE_VANISHES) play_answer(move);
    else if (move >= FOLLOW_MOVE_BY_HAND && move != FOLLOW_MOVE_RESTART) play_channel(move);
    else play_program(move);
    follow_hear();
}

void follow_go_online(void) {
    follow_play(FOLLOW_MOVE_APPROVE);
    follow_wait(FOLLOW_SENT_S);
    follow_play(FOLLOW_MOVE_ANSWER_DONE);
    follow_wait(FOLLOW_SETTLED_S);
}
