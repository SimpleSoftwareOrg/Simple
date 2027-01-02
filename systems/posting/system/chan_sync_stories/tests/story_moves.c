#include "systems/posting/system/chan_sync_stories/tests/story_moves.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

#include "systems/posting/system/chan_sync_stories/tests/story_answers.h"
#include "systems/posting/system/chan_sync_stories/tests/story_world.h"

enum { MOVES_MANY = 30, MOVES_MANY_EDITS = 6, MOVES_SPELL = 6, MOVES_BACK_S = 900, MOVES_AHEAD_S = 7200, MOVES_ALMOST_LATE_S = STORY_LIMIT_S - 600 };

static const char *const move_names[STORY_MOVES] = {
    [STORY_MOVE_POST] = "a new post is due",
    [STORY_MOVE_OLD_POST] = "a post is due that is almost too late",
    [STORY_MOVE_MANY_POSTS] = "thirty posts are due",
    [STORY_MOVE_SECOND_TEXT] = "a new text of a post that was sent",
    [STORY_MOVE_POST_AGAIN] = "the waiting posts are offered again",
    [STORY_MOVE_EDIT] = "a message is to be corrected",
    [STORY_MOVE_DELETE] = "a message is to be deleted",
    [STORY_MOVE_MANY_EDITS] = "six messages are to be corrected",
    [STORY_MOVE_LEAVE] = "the call leaves",
    [STORY_MOVE_ANSWER_OK] = "answer: done",
    [STORY_MOVE_ANSWER_REFUSED] = "answer: refused",
    [STORY_MOVE_ANSWER_KEY_REFUSED] = "answer: the key is refused",
    [STORY_MOVE_ANSWER_LIMITED] = "answer: too many calls",
    [STORY_MOVE_ANSWER_BUSY] = "answer: nothing left, busy here",
    [STORY_MOVE_ANSWER_UNREACHABLE] = "answer: not reached",
    [STORY_MOVE_ANSWER_LOST_BUT_DONE] = "answer lost, it was done",
    [STORY_MOVE_ANSWER_LOST] = "answer lost, it was not done",
    [STORY_MOVE_ANSWER_SERVER_FAULT] = "answer: a fault over there",
    [STORY_MOVE_ANSWER_NO_KEY] = "answer: no key here",
    [STORY_MOVE_ANSWER_STORE_LOCKED] = "answer: the key store is locked",
    [STORY_MOVE_ANSWER_NOT_LISTED] = "answer: done, a look says it is not there",
    [STORY_MOVE_KEEPS_ON] = "the next answers are like the last one",
    [STORY_MOVE_ANSWER_TWICE] = "the last answer comes a second time",
    [STORY_MOVE_ANSWER_LATE] = "an answer from before the restart comes",
    [STORY_MOVE_RESTART_DONE] = "restart, what had left was done",
    [STORY_MOVE_RESTART_LOST] = "restart, what had left was not done",
    [STORY_MOVE_SWITCH_ON] = "a person switches the channel on",
    [STORY_MOVE_SWITCH_OFF] = "a person switches the channel off",
    [STORY_MOVE_DISABLE] = "a person disables the channel",
    [STORY_MOVE_ENABLE] = "a person enables the channel",
    [STORY_MOVE_BY_HAND] = "the channel is worked by hand now",
    [STORY_MOVE_BACK_TO_NORMAL] = "the channel has its first settings again",
    [STORY_MOVE_OTHER_SERVICE] = "the channel gets another service",
    [STORY_MOVE_STORE_LOCKED] = "the key store is seen locked",
    [STORY_MOVE_STORE_OPEN] = "the key store is seen open",
    [STORY_MOVE_CLOCK_BACK] = "the clock is set back",
    [STORY_MOVE_CLOCK_AHEAD] = "the clock is set ahead",
    [STORY_MOVE_PERSON_LOOKS] = "a person says how an unclear post ended",
    [STORY_MOVE_PERSON_POSTS] = "a person posts a waiting post by hand",
    [STORY_MOVE_PERSON_TAKES] = "a person takes a waiting change over",
};

const char *story_move_name(story_move move) {
    return move < STORY_MOVES ? move_names[move] : move_names[STORY_MOVE_POST];
}

static void offer_post(uint32_t number) {
    story_world *world = story_now();
    const story_pub *pub = &world->pubs[number];
    editorial_pub_due event = {.due_utc = pub->due_utc, .revision = number + 1u, .channel = pub->channel, .mode = EDITORIAL_MODE_API};
    story_make_id(event.pub_id, number + 1u);
    story_make_id(event.post_id, pub->post);
    story_step(BENCH_PUB_DUE_KIND, &event, sizeof event);
}

static void offer_change(uint32_t number) {
    story_world *world = story_now();
    const story_pub *pub = &world->pubs[number];
    editorial_pub_follow_op event = {.revision = number + 1u, .operation = testfit_u8(pub->operation), .channel = pub->channel};
    story_make_id(event.pub_id, number + 1u);
    story_make_id(event.old_pub_id, pub->target + 1u);
    story_make_id(event.post_id, pub->post);
    story_step(BENCH_PUB_FOLLOW_KIND, &event, sizeof event);
}

static void offer(uint32_t number) {
    story_pub *pub = &story_now()->pubs[number];
    pub->end = STORY_FREE;
    if (pub->operation == CHANNELS_OP_SEND) offer_post(number);
    else offer_change(number);
    pub->end = story_in_queue(number) ? STORY_OPEN : STORY_NO_ROOM;
}

static uint32_t add_pub(const story_pub *pub) {
    story_world *world = story_now();
    const uint32_t number = world->pub_count;
    if (number >= STORY_PUBS) return STORY_NOBODY;
    world->pubs[number] = *pub;
    world->pub_count += 1u;
    return number;
}

static void hold_row(uint32_t number) {
    const story_pub *pub = &story_now()->pubs[number];
    posting_book_pub *row = story_row(number);
    memset(row, 0, sizeof *row);
    story_make_id(row->pub_id, number + 1u);
    story_make_id(row->post_id, pub->post);
    row->due_utc = pub->due_utc;
    row->revision = number + 1u;
    row->channel = pub->channel;
    row->mode = POSTING_BOOK_MODE_API;
    row->state = POSTING_BOOK_PUB_DUE;
    row->used = 1;
}

static void add_post(uint32_t channel, uint32_t post, int64_t due_utc) {
    const story_pub pub = {.due_utc = due_utc, .post = post, .operation = CHANNELS_OP_SEND, .channel = testfit_u8(channel)};
    const uint32_t number = add_pub(&pub);
    if (number == STORY_NOBODY) return;
    hold_row(number);
    offer(number);
}

static void new_post(uint32_t channel, uint32_t old_s) {
    story_world *world = story_now();
    world->next_post += 1u;
    add_post(channel, world->next_post, story_utc() - old_s);
}

static void second_text(uint32_t channel) {
    const story_world *world = story_now();
    for (uint32_t number = world->pub_count; number > 0; number--) {
        const story_pub *pub = &world->pubs[number - 1u];
        if (pub->channel != channel || pub->operation != CHANNELS_OP_SEND || pub->end == STORY_NO_ROOM) continue;
        add_post(channel, pub->post, story_utc());
        return;
    }
}

static uint32_t find_message(uint32_t channel) {
    const story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) {
        const story_pub *pub = &world->pubs[number];
        const bool is_live = pub->operation == CHANNELS_OP_SEND && story_row(number)->state == POSTING_BOOK_PUB_LIVE;
        if (pub->channel == channel && is_live && story_row(number)->is_closed == 0 && pub->is_changing == 0) return number;
    }
    return STORY_NOBODY;
}

static void new_change(uint32_t channel, uint16_t operation) {
    story_world *world = story_now();
    const uint32_t target = find_message(channel);
    story_pub pub = {.target = target, .operation = operation, .channel = testfit_u8(channel)};
    uint32_t number;
    if (target == STORY_NOBODY) return;
    pub.post = world->pubs[target].post;
    number = add_pub(&pub);
    if (number == STORY_NOBODY) return;
    world->pubs[target].is_changing = 1;
    if (operation == CHANNELS_OP_DELETE) posting_book_note_deletion(story_row(target), POSTING_BOOK_DELETION_RUNS);
    offer(number);
}

static void offer_again(uint32_t channel) {
    const story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) {
        const story_end end = world->pubs[number].end;
        if (world->pubs[number].channel == channel && (end == STORY_OPEN || end == STORY_NO_ROOM)) offer(number);
    }
}

void story_offer_waiting(void) {
    for (uint32_t channel = 1; channel <= STORY_CHANNELS; channel++) {
        if (story_now()->views[channel].has_room_again == 0) continue;
        offer_again(channel);
        story_now()->views[channel].has_room_again = 0;
    }
}

static void person_looks(uint32_t channel) {
    story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) {
        story_pub *pub = &world->pubs[number];
        if (pub->channel != channel || pub->end != STORY_NAMED) continue;
        pub->end = STORY_ENDED;
        if (pub->operation == CHANNELS_OP_DELETE && world->pubs[pub->target].is_online == 0) story_row(pub->target)->is_closed = 1;
        if (pub->operation == CHANNELS_OP_DELETE) posting_book_note_deletion(story_row(pub->target), POSTING_BOOK_DELETION_NONE);
        if (pub->operation != CHANNELS_OP_SEND) return;
        posting_book_note_arrived(story_row(number));
        if (pub->is_online == 0) story_row(number)->state = POSTING_BOOK_PUB_FAILED;
        return;
    }
}

static bool post_is_untouched(uint32_t channel, uint32_t post) {
    const story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) {
        const story_pub *pub = &world->pubs[number];
        const posting_book_pub *row = story_row(number);
        if (pub->channel != channel || pub->post != post || pub->operation != CHANNELS_OP_SEND) continue;
        if (pub->is_online != 0 || row->is_call_out != 0 || row->is_lost != 0) return false;
    }
    return true;
}

static void person_posts(uint32_t channel) {
    story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) {
        const story_pub *pub = &world->pubs[number];
        if (pub->channel != channel || pub->end != STORY_OPEN || pub->operation != CHANNELS_OP_SEND) continue;
        if (!post_is_untouched(channel, pub->post)) continue;
        story_far_makes(number);
        posting_book_note_arrived(story_row(number));
        return;
    }
}

static void person_takes(uint32_t channel) {
    story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) {
        story_pub *pub = &world->pubs[number];
        editorial_pub_follow_alert event = {.revision = number + 1u, .channel = pub->channel, .reason = 1};
        if (pub->channel != channel || pub->end != STORY_OPEN || pub->operation == CHANNELS_OP_SEND) continue;
        if (world->calls[channel].state != STORY_CALL_NONE && world->calls[channel].pub == number) continue;
        story_make_id(event.pub_id, number + 1u);
        story_make_id(event.post_id, pub->post);
        pub->end = STORY_NAMED;
        world->pubs[pub->target].is_changing = 0;
        story_step(BENCH_FOLLOW_ALERT_KIND, &event, sizeof event);
        return;
    }
}

static void set_channel(uint32_t channel, uint8_t mode, uint8_t enabled) {
    unsigned char bytes[sizeof(editorial_channel_set) + 4] = {0};
    const editorial_channel_set event = {.channel = testfit_u8(channel), .mode = mode, .enabled = enabled, .lang_count = 1, .name_bytes = 4};
    story_view *view = &story_now()->views[channel];
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, "name", 4);
    view->is_enabled = enabled;
    view->is_by_hand = mode == EDITORIAL_MODE_API ? 0 : 1;
    if (enabled == 0 || mode != EDITORIAL_MODE_API) view->is_on = 0;
    posting_last_look_enabled(&story_stage_content()->last_look, testfit_u8(channel), enabled != 0);
    story_step(BENCH_CHANNEL_SET_KIND, bytes, sizeof bytes);
}

static void set_service(uint32_t channel, uint8_t service) {
    const editorial_channel_desc event = {.channel = testfit_u8(channel), .mode = EDITORIAL_MODE_API, .service = service, .enabled = 1,
                                          .outcome_class = channel == STORY_RECORD ? EDITORIAL_CLASS_RECORD_ONLY : EDITORIAL_CLASS_LISTING,
                                          .lang_count = 1, .langs = {'e', 'n'}, .min_gap_s = STORY_GAP_S,
                                          .flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE};
    story_view *view = &story_now()->views[channel];
    if (view->service != service) {
        view->is_on = 0;
        view->quiet_until_s = 0;
    }
    view->service = service;
    view->is_enabled = 1;
    posting_last_look_enabled(&story_stage_content()->last_look, testfit_u8(channel), true);
    story_step(BENCH_CHANNEL_DESC_KIND, &event, sizeof event);
}

static uint8_t first_service(uint32_t channel) {
    static const uint8_t services[STORY_CHANNELS + 1] = {0, CHANNELS_SERVICE_BOT, CHANNELS_SERVICE_SOCIAL_FEED, CHANNELS_SERVICE_BUSINESS};
    return services[channel];
}

static void back_to_normal(uint32_t channel) {
    set_channel(channel, EDITORIAL_MODE_API, 1);
    set_service(channel, first_service(channel));
}

static void set_switch(uint32_t channel, uint8_t enabled) {
    const channels_switch_set event = {.person = 42, .channel = testfit_u8(channel), .enabled = enabled};
    story_view *view = &story_now()->views[channel];
    view->is_on = enabled;
    view->lost_its_key = 0;
    posting_last_look_switch(&story_stage_content()->last_look, testfit_u8(channel), enabled != 0);
    if (enabled != 0) {
        view->is_stopped = 0;
        view->misses = 0;
    }
    story_step(CHANNELS_SWITCH_SET, &event, sizeof event);
    if (enabled != 0 && story_stage_book()->channels[channel - 1u].halted != 0) {
        story_break(STORY_RULE_STOPS, "a person switched the channel on and it is still stopped");
    }
}

static void see_store(uint8_t state) {
    const channels_store_seen event = {.at_utc = story_utc(), .state = state};
    story_step(CHANNELS_STORE_SEEN, &event, sizeof event);
}

static void play_channel(story_move move, uint32_t channel) {
    if (move == STORY_MOVE_SWITCH_ON) set_switch(channel, 1);
    if (move == STORY_MOVE_SWITCH_OFF) set_switch(channel, 0);
    if (move == STORY_MOVE_DISABLE) set_channel(channel, EDITORIAL_MODE_API, 0);
    if (move == STORY_MOVE_ENABLE) set_channel(channel, EDITORIAL_MODE_API, 1);
    if (move == STORY_MOVE_BY_HAND) set_channel(channel, EDITORIAL_MODE_MANUAL, 1);
    if (move == STORY_MOVE_BACK_TO_NORMAL) back_to_normal(channel);
    if (move == STORY_MOVE_OTHER_SERVICE) set_service(channel, CHANNELS_SERVICE_BROADCAST);
}

static void play_around(story_move move) {
    if (move == STORY_MOVE_STORE_LOCKED) see_store(CHANNELS_STORE_LOCKED);
    if (move == STORY_MOVE_STORE_OPEN) see_store(CHANNELS_STORE_OPEN);
    if (move == STORY_MOVE_CLOCK_BACK) story_now()->ahead_s -= MOVES_BACK_S;
    if (move == STORY_MOVE_CLOCK_AHEAD) story_now()->ahead_s += MOVES_AHEAD_S;
}

static void play_posts(story_move move, uint32_t channel) {
    if (move == STORY_MOVE_POST) new_post(channel, 0);
    if (move == STORY_MOVE_OLD_POST) new_post(channel, MOVES_ALMOST_LATE_S);
    for (uint32_t count = 0; move == STORY_MOVE_MANY_POSTS && count < MOVES_MANY; count++) new_post(channel, 0);
    if (move == STORY_MOVE_SECOND_TEXT) second_text(channel);
    if (move == STORY_MOVE_POST_AGAIN) offer_again(channel);
}

static void play_changes(story_move move, uint32_t channel) {
    if (move == STORY_MOVE_EDIT) new_change(channel, CHANNELS_OP_EDIT);
    if (move == STORY_MOVE_DELETE) new_change(channel, CHANNELS_OP_DELETE);
    for (uint32_t count = 0; move == STORY_MOVE_MANY_EDITS && count < MOVES_MANY_EDITS; count++) new_change(channel, CHANNELS_OP_EDIT);
}

static void play_person(story_move move, uint32_t channel) {
    if (move == STORY_MOVE_PERSON_LOOKS) person_looks(channel);
    if (move == STORY_MOVE_PERSON_POSTS) person_posts(channel);
    if (move == STORY_MOVE_PERSON_TAKES) person_takes(channel);
}

static void play_calls(story_move move, uint32_t channel) {
    if (move == STORY_MOVE_LEAVE) story_leave(channel);
    if (move >= STORY_MOVE_ANSWER_OK && move <= STORY_MOVE_ANSWER_NOT_LISTED) story_answer(move, channel);
    if (move == STORY_MOVE_KEEPS_ON) story_now()->views[channel].spell_left = MOVES_SPELL;
    if (move == STORY_MOVE_ANSWER_TWICE) story_answer_twice(channel);
    if (move == STORY_MOVE_ANSWER_LATE) story_answer_late(channel);
    if (move == STORY_MOVE_RESTART_DONE || move == STORY_MOVE_RESTART_LOST) story_restart(move);
}

void story_play(story_move move, uint32_t channel) {
    if (story_now()->broken != STORY_RULE_NONE) return;
    story_note(story_move_name(move), channel, 0);
    play_posts(move, channel);
    play_changes(move, channel);
    play_person(move, channel);
    play_calls(move, channel);
    play_channel(move, channel);
    play_around(move);
    story_offer_waiting();
}
