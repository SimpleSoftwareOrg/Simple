#include "systems/posting/channels/chan_sync/stories/tests/story_world.h"

static const char *const rule_names[STORY_RULES] = {
    [STORY_RULE_NONE] = "none",
    [STORY_RULE_ONE_MESSAGE] = "online_twice",
    [STORY_RULE_SHUT] = "left_while_shut",
    [STORY_RULE_IN_TIME] = "left_too_late",
    [STORY_RULE_APART] = "left_too_close",
    [STORY_RULE_NOTHING_LOST] = "lost_silently",
    [STORY_RULE_STOPS] = "wrong_stop",
    [STORY_RULE_TRUE_WORDS] = "untrue_word",
    [STORY_RULE_SAME_BOOK] = "book_differs",
};

const char *story_rule_name(story_rule rule) {
    return rule < STORY_RULES ? rule_names[rule] : rule_names[STORY_RULE_NONE];
}

static void judge_pub(uint32_t number) {
    const story_pub *pub = &story_now()->pubs[number];
    const uint8_t kind = pub->operation == CHANNELS_OP_SEND ? CHAN_NO_ROOM_SEND : CHAN_NO_ROOM_FOLLOW;
    const chan_sync_channel *chan = &story_stage_book()->channels[pub->channel - 1u];
    if (pub->end == STORY_OPEN && !story_in_queue(number)) {
        story_break(STORY_RULE_NOTHING_LOST, "it is not in the queue, has no end, and nobody was told");
    }
    if (pub->end == STORY_NO_ROOM && (chan->no_room & kind) == 0 && story_now()->views[pub->channel].has_room_again == 0) {
        story_break(STORY_RULE_NOTHING_LOST, "it found no place in the queue and the module forgot that");
    }
}

static void judge_channel(uint8_t channel) {
    const story_view *view = &story_now()->views[channel];
    const chan_sync_channel *chan = &story_stage_book()->channels[channel - 1u];
    if (chan->halted != 0 && view->is_stopped == 0 && chan->refresh_pending == 0 && !chan_sync_refresh_flying(story_stage_book())) {
        story_break(STORY_RULE_STOPS, "a channel stopped and nobody was told");
    }
}

void story_judge_step(void) {
    const story_world *world = story_now();
    for (uint32_t number = 0; number < world->pub_count; number++) judge_pub(number);
    for (uint8_t channel = 1; channel <= STORY_CHANNELS; channel++) judge_channel(channel);
}

void story_judge_rest(void) {
    const story_world *world = story_now();
    if (world->broken != STORY_RULE_NONE) return;
    for (uint32_t number = 0; number < world->pub_count; number++) {
        if (world->pubs[number].end == STORY_OPEN || world->pubs[number].end == STORY_NO_ROOM) {
            story_break(STORY_RULE_NOTHING_LOST, "all is well again and it still waits for good");
        }
    }
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        if (story_stage_book()->items[index].phase != CHAN_PHASE_FREE) story_break(STORY_RULE_NOTHING_LOST, "a place in the queue never comes free");
    }
    if (!story_stage_refolds()) story_break(STORY_RULE_SAME_BOOK, "the journal folds to another book");
}
