#include "systems/posting/channels/chan_sync/stories/tests/story_world.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/stories/tests/story_answers.h"

enum { WORLD_MICROS = 1000000, WORLD_WAKES_MOST = 4000, WORLD_ROUNDS_MOST = 1500, WORLD_FIRST_S = 100 };

static story_world world;

story_world *story_now(void) {
    return &world;
}

void story_tell(bool is_told) {
    world.is_told = is_told;
}

void story_note(const char *what, uint32_t channel, uint32_t number) {
    if (world.is_told) (void)fprintf(stderr, "sim: at %u s: %s, channel %u, %u\n", world.now_s, what, channel, number);
}

void story_break(story_rule rule, const char *how) {
    if (world.broken != STORY_RULE_NONE) return;
    world.broken = rule;
    world.how = how;
    if (world.is_told) (void)fprintf(stderr, "sim: at %u s: BROKEN %s: %s\n", world.now_s, story_rule_name(rule), how);
}

int64_t story_utc(void) {
    return world.base_s + world.ahead_s + world.now_s;
}

void story_make_id(uint8_t dest[CHANNELS_ID_BYTES], uint32_t number) {
    memset(dest, 0, CHANNELS_ID_BYTES);
    memcpy(dest, &number, sizeof number);
}

uint32_t story_find(const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    uint32_t number = 0;
    memcpy(&number, pub_id, sizeof number);
    return number >= 1u && number <= world.pub_count ? number - 1u : STORY_NOBODY;
}

posting_book_pub *story_row(uint32_t pub) {
    return &story_stage_content()->pubs[pub];
}

bool story_in_queue(uint32_t pub) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    story_make_id(pub_id, pub + 1u);
    return chan_sync_find_by_pub(story_stage_book(), pub_id) < CHAN_SYNC_QUEUE_CAP;
}

void story_step(uint16_t kind, const void *payload, uint32_t bytes) {
    const story_event event = {.payload = payload, .time_us = story_utc() * WORLD_MICROS, .bytes = bytes, .kind = kind};
    story_output output;
    if (world.broken != STORY_RULE_NONE) return;
    world.steps += 1u;
    if (!story_stage_step(&event)) story_break(STORY_RULE_SAME_BOOK, "the module refused an event");
    while (story_stage_next(&output)) story_hear_output(output.kind, output.payload, output.bytes);
    story_judge_step();
}

static void tick(void) {
    clock_tick event = {.at_s = world.now_s, .asked_s = world.wake_at_s};
    if (world.now_s > world.last_tick_s) event.missed = world.now_s - world.last_tick_s - 1u;
    world.wake_at_s = 0;
    world.last_tick_s = world.now_s;
    story_step(CHANNELS_CLOCK_TICK, &event, sizeof event);
    story_offer_waiting();
    story_answer_spells();
}

static bool next_wake(uint32_t until_s) {
    if (world.wake_at_s == 0 || world.wake_at_s > until_s || world.broken != STORY_RULE_NONE) return false;
    if (world.wake_at_s > world.now_s) world.now_s = world.wake_at_s;
    tick();
    return true;
}

void story_wait(uint32_t seconds) {
    const uint32_t until_s = world.now_s + seconds;
    uint32_t wakes = 0;
    while (wakes < WORLD_WAKES_MOST && next_wake(until_s)) wakes++;
    if (wakes >= WORLD_WAKES_MOST) story_break(STORY_RULE_NOTHING_LOST, "the module never comes to rest");
    if (world.now_s < until_s) world.now_s = until_s;
}

static void describe(uint8_t channel, uint8_t service, uint8_t outcome_class) {
    const editorial_channel_desc desc = {.channel = channel, .mode = EDITORIAL_MODE_API, .outcome_class = outcome_class,
                                         .service = service, .enabled = 1, .lang_count = 1, .langs = {'e', 'n'},
                                         .flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, .min_gap_s = STORY_GAP_S};
    world.views[channel] = (story_view){.is_enabled = 1, .service = service};
    story_step(BENCH_CHANNEL_DESC_KIND, &desc, sizeof desc);
}

void story_open(void) {
    const bool is_told = world.is_told;
    memset(&world, 0, sizeof world);
    world.is_told = is_told;
    world.base_s = BENCH_BASE_TIME_S;
    world.now_s = WORLD_FIRST_S;
    world.last_tick_s = WORLD_FIRST_S;
    world.starts = 1;
    if (!story_stage_open()) story_break(STORY_RULE_SAME_BOOK, "the stage does not open");
    describe(STORY_RECORD, CHANNELS_SERVICE_BOT, EDITORIAL_CLASS_RECORD_ONLY);
    describe(STORY_LISTED, CHANNELS_SERVICE_SOCIAL_FEED, EDITORIAL_CLASS_LISTING);
    describe(STORY_TOKEN, CHANNELS_SERVICE_BUSINESS, EDITORIAL_CLASS_LISTING);
    for (uint32_t channel = 1; channel <= STORY_CHANNELS; channel++) story_play(STORY_MOVE_SWITCH_ON, channel);
}

static bool answer_somebody(void) {
    for (uint32_t channel = 1; channel <= STORY_CHANNELS; channel++) {
        if (world.calls[channel].state == STORY_CALL_NONE) continue;
        story_play(STORY_MOVE_ANSWER_OK, channel);
        return true;
    }
    return false;
}

void story_settle(void) {
    uint32_t rounds = 0;
    story_play(STORY_MOVE_STORE_OPEN, STORY_RECORD);
    for (uint32_t channel = 1; channel <= STORY_CHANNELS; channel++) {
        world.views[channel].spell_left = 0;
        story_play(STORY_MOVE_BACK_TO_NORMAL, channel);
        story_play(STORY_MOVE_SWITCH_ON, channel);
    }
    while (rounds < WORLD_ROUNDS_MOST && (answer_somebody() || next_wake(UINT32_MAX))) rounds++;
    if (rounds >= WORLD_ROUNDS_MOST) story_break(STORY_RULE_NOTHING_LOST, "the module never comes to rest");
    story_judge_rest();
}
