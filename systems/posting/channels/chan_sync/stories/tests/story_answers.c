#include "systems/posting/channels/chan_sync/stories/tests/story_answers.h"

#include <string.h>

#include "systems/posting/channels/chan_sync/stories/tests/story_world.h"

enum { ANSWER_WAIT_S = 600, ANSWER_TOKEN_S = 3600 };

typedef struct answer_kind {
    uint16_t http_status;
    uint8_t outcome;
    uint8_t flags;
    uint8_t is_done;
    uint8_t is_failure;
} answer_kind;

static const answer_kind answer_kinds[STORY_MOVES] = {
    [STORY_MOVE_ANSWER_OK] = {200, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED, 1, 0},
    [STORY_MOVE_ANSWER_NOT_LISTED] = {200, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_EXCHANGED, 1, 0},
    [STORY_MOVE_ANSWER_REFUSED] = {400, OUTCALL_OUTCOME_REFUSED, CHANNELS_DONE_FLAG_EXCHANGED, 0, 1},
    [STORY_MOVE_ANSWER_KEY_REFUSED] = {401, OUTCALL_OUTCOME_UNAUTHORIZED, CHANNELS_DONE_FLAG_EXCHANGED, 0, 1},
    [STORY_MOVE_ANSWER_LIMITED] = {429, OUTCALL_OUTCOME_LIMITED, CHANNELS_DONE_FLAG_EXCHANGED, 0, 1},
    [STORY_MOVE_ANSWER_BUSY] = {0, OUTCALL_OUTCOME_LIMITED, CHANNELS_DONE_FLAG_NOT_SENT, 0, 1},
    [STORY_MOVE_ANSWER_UNREACHABLE] = {0, OUTCALL_OUTCOME_UNREACHABLE, CHANNELS_DONE_FLAG_NOT_SENT, 0, 1},
    [STORY_MOVE_ANSWER_LOST_BUT_DONE] = {0, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_DONE_FLAG_EXCHANGED, 1, 1},
    [STORY_MOVE_ANSWER_LOST] = {0, OUTCALL_OUTCOME_LOST, 0, 0, 1},
    [STORY_MOVE_ANSWER_SERVER_FAULT] = {503, OUTCALL_OUTCOME_UNREACHABLE, CHANNELS_DONE_FLAG_EXCHANGED, 0, 1},
    [STORY_MOVE_ANSWER_NO_KEY] = {0, OUTCALL_OUTCOME_NOT_CONFIGURED, CHANNELS_DONE_FLAG_NOT_SENT, 0, 1},
    [STORY_MOVE_ANSWER_STORE_LOCKED] = {0, OUTCALL_OUTCOME_KEY_LOCKED, CHANNELS_DONE_FLAG_NOT_SENT, 0, 1},
};

static bool is_change(uint16_t operation) {
    return operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE;
}

static bool somebody_else_is_online(uint32_t number) {
    const story_world *world = story_now();
    const story_pub *pub = &world->pubs[number];
    for (uint32_t index = 0; index < world->pub_count; index++) {
        const story_pub *other = &world->pubs[index];
        if (other->is_online != 0 && other->post == pub->post && other->channel == pub->channel) return true;
    }
    return false;
}

void story_far_makes(uint32_t pub) {
    story_pub *made = &story_now()->pubs[pub];
    if (somebody_else_is_online(pub)) story_break(STORY_RULE_ONE_MESSAGE, "a second message of a post that is online");
    made->is_online = 1;
    made->was_online = 1;
}

static void far_does(const story_call *call) {
    if (call->pub == STORY_NOBODY) return;
    if (call->operation == CHANNELS_OP_SEND) story_far_makes(call->pub);
    if (call->operation == CHANNELS_OP_DELETE) story_now()->pubs[story_now()->pubs[call->pub].target].is_online = 0;
}

static void look_at_far_side(const story_call *call, story_move move, channels_done_arg *arg) {
    const story_pub *pub = &story_now()->pubs[call->pub];
    arg->check_verdict = CHANNELS_CHECK_UNSURE;
    if (move == STORY_MOVE_ANSWER_NOT_LISTED) arg->check_verdict = CHANNELS_CHECK_ABSENT;
    if (move == STORY_MOVE_ANSWER_OK) arg->check_verdict = pub->is_online != 0 ? CHANNELS_CHECK_PRESENT : CHANNELS_CHECK_ABSENT;
}

static outcall_done fill_done(const story_call *call, story_move move) {
    const answer_kind *kind = &answer_kinds[move];
    outcall_done done = {.call = call->number, .service = call->service, .operation = call->operation,
                         .http_status = kind->http_status, .outcome = kind->outcome, .attempts = 1};
    channels_done_arg arg = {.flags = kind->flags};
    if (move == STORY_MOVE_ANSWER_LIMITED) done.retry_after_s = ANSWER_WAIT_S;
    if (move == STORY_MOVE_ANSWER_BUSY || move == STORY_MOVE_ANSWER_STORE_LOCKED) done.attempts = 0;
    if (move == STORY_MOVE_ANSWER_KEY_REFUSED && call->service == CHANNELS_SERVICE_BUSINESS) arg.flags |= CHANNELS_DONE_FLAG_REFRESH;
    if (call->operation == CHANNELS_OP_CHECK) look_at_far_side(call, move, &arg);
    if (call->operation == CHANNELS_OP_TOKEN_REFRESH && kind->outcome == OUTCALL_OUTCOME_OK) {
        arg.flags |= CHANNELS_DONE_FLAG_CAPTURED;
        arg.expires_in_s = ANSWER_TOKEN_S;
    }
    memcpy(done.done_arg, &arg, sizeof arg);
    return done;
}

static bool is_known_stop_of_a_changed_service(uint32_t channel, const story_call *call) {
    return call->operation == CHANNELS_OP_TOKEN_REFRESH && call->service != story_now()->views[channel].service;
}

static bool is_open_look(const story_call *call, story_move move) {
    if (call->operation != CHANNELS_OP_CHECK) return false;
    return move != STORY_MOVE_ANSWER_OK || story_now()->pubs[call->pub].is_online == 0;
}

static bool loses_its_key(const story_call *call, uint8_t outcome) {
    if (call->operation == CHANNELS_OP_TOKEN_REFRESH && outcome == OUTCALL_OUTCOME_REFUSED) return true;
    return outcome == OUTCALL_OUTCOME_UNAUTHORIZED || outcome == OUTCALL_OUTCOME_NOT_CONFIGURED;
}

static void count_answer(uint32_t channel, const story_call *call, story_move move) {
    const answer_kind *kind = &answer_kinds[move];
    story_view *view = &story_now()->views[channel];
    if (kind->is_failure == 0 && !is_open_look(call, move)) view->misses = 0;
    else if (kind->outcome != OUTCALL_OUTCOME_REFUSED || !is_change(call->operation)) view->misses += 1;
    if (loses_its_key(call, kind->outcome)) view->lost_its_key = 1;
    view->was_refused = kind->outcome == OUTCALL_OUTCOME_REFUSED ? 1 : 0;
    if (is_known_stop_of_a_changed_service(channel, call)) {
        view->lost_its_key = 1;
        return;
    }
    if (move == STORY_MOVE_ANSWER_LIMITED) view->quiet_until_s = story_now()->now_s + ANSWER_WAIT_S;
}

static void deliver(uint32_t channel, const outcall_done *done) {
    story_now()->last_done[channel] = *done;
    story_now()->calls[channel].state = STORY_CALL_NONE;
    story_step(CHANNELS_OUTCALL_DONE, done, sizeof *done);
}

static bool may_leave(uint32_t channel) {
    const story_world *world = story_now();
    const story_call *call = &world->calls[channel];
    uint8_t pub_id[CHANNELS_ID_BYTES];
    posting_content_call question = {.pub_id = pub_id, .time_us = story_utc() * 1000000, .operation = call->operation};
    if (call->pub == STORY_NOBODY || call->operation == CHANNELS_OP_CHECK) return true;
    story_make_id(pub_id, call->pub + 1u);
    return world->views[channel].is_by_hand == 0 && posting_content_stays(story_stage_content(), &question) == POSTING_STAY_NOT;
}

static void hold_back(uint32_t channel) {
    const story_call *call = &story_now()->calls[channel];
    outcall_done done = {.call = call->number, .service = call->service, .operation = call->operation,
                         .outcome = OUTCALL_OUTCOME_REFUSED};
    const channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    memcpy(done.done_arg, &arg, sizeof arg);
    story_now()->views[channel].was_refused = 0;
    story_note("the last look holds the call back, operation", channel, call->operation);
    deliver(channel, &done);
}

void story_leave(uint32_t channel) {
    story_world *world = story_now();
    story_call *call = &world->calls[channel];
    const outcall_go event = {.starts = world->starts, .call = call->number, .budget_ms = CHAN_SYNC_BUDGET_MS,
                              .operation = call->operation, .service = call->service, .attempt = 1};
    if (call->state != STORY_CALL_WAITS) return;
    if (!may_leave(channel)) {
        hold_back(channel);
        return;
    }
    call->state = STORY_CALL_LEFT;
    if (call->pub != STORY_NOBODY && call->operation == CHANNELS_OP_SEND) story_row(call->pub)->sent.has_left = 1;
    story_step(CHANNELS_OUTCALL_GO, &event, sizeof event);
}

void story_answer(story_move move, uint32_t channel) {
    const story_call *call = &story_now()->calls[channel];
    outcall_done done;
    story_leave(channel);
    if (call->state != STORY_CALL_LEFT) return;
    if (answer_kinds[move].is_done != 0) far_does(call);
    story_now()->last_answer[channel] = move;
    count_answer(channel, call, move);
    done = fill_done(call, move);
    deliver(channel, &done);
}

void story_answer_spells(void) {
    story_world *world = story_now();
    for (uint32_t channel = 1; channel <= STORY_CHANNELS; channel++) {
        if (world->views[channel].spell_left == 0 || world->calls[channel].state == STORY_CALL_NONE) continue;
        world->views[channel].spell_left -= 1;
        story_note("the same answer again", channel, world->last_answer[channel]);
        story_answer(world->last_answer[channel] == STORY_MOVE_POST ? STORY_MOVE_ANSWER_OK : world->last_answer[channel], channel);
    }
}

void story_answer_twice(uint32_t channel) {
    const outcall_done done = story_now()->last_done[channel];
    if (done.call != 0) story_step(CHANNELS_OUTCALL_DONE, &done, sizeof done);
}

void story_answer_late(uint32_t channel) {
    const outcall_done done = story_now()->stray[channel];
    story_now()->stray[channel] = (outcall_done){0};
    if (done.call != 0) story_step(CHANNELS_OUTCALL_DONE, &done, sizeof done);
}

static void lose_call(uint32_t channel, story_move move) {
    story_world *world = story_now();
    story_call *call = &world->calls[channel];
    if (call->state != STORY_CALL_LEFT) return;
    if (move == STORY_MOVE_RESTART_DONE) far_does(call);
    world->stray[channel] = fill_done(call, move == STORY_MOVE_RESTART_DONE ? STORY_MOVE_ANSWER_OK : STORY_MOVE_ANSWER_LOST);
    world->views[channel].misses += 1;
    if (call->operation == CHANNELS_OP_TOKEN_REFRESH) world->views[channel].lost_its_key = 1;
    call->state = STORY_CALL_NONE;
}

void story_restart(story_move move) {
    story_world *world = story_now();
    ev_started event = {.starts = world->starts + 1u};
    for (uint32_t channel = 1; channel <= STORY_CHANNELS; channel++) lose_call(channel, move);
    if (!story_stage_refolds()) story_break(STORY_RULE_SAME_BOOK, "the journal folds to another book");
    world->starts += 1u;
    world->wake_at_s = 0;
    story_step(EV_KIND_STARTED, &event, sizeof event);
    if (world->wake_at_s == 0) world->wake_at_s = world->now_s + 1u;
}
