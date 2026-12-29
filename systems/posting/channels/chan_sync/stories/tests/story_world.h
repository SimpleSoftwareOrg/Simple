#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_STORIES_TESTS_STORY_WORLD_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SYNC_STORIES_TESTS_STORY_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/channels/chan_sync/stories/tests/story_moves.h"
#include "systems/posting/channels/chan_sync/stories/tests/story_stage.h"

enum { STORY_CHANNELS = 3, STORY_PUBS = 224, STORY_NOBODY = STORY_PUBS, STORY_GAP_S = 300, STORY_LIMIT_S = 21600 };

typedef enum story_channel {
    STORY_RECORD = 1,
    STORY_LISTED = 2,
    STORY_TOKEN = 3
} story_channel;

typedef enum story_rule {
    STORY_RULE_NONE = 0,
    STORY_RULE_ONE_MESSAGE,
    STORY_RULE_SHUT,
    STORY_RULE_IN_TIME,
    STORY_RULE_APART,
    STORY_RULE_NOTHING_LOST,
    STORY_RULE_STOPS,
    STORY_RULE_TRUE_WORDS,
    STORY_RULE_SAME_BOOK,
    STORY_RULES
} story_rule;

typedef enum story_end {
    STORY_FREE = 0,
    STORY_OPEN,
    STORY_NO_ROOM,
    STORY_ENDED,
    STORY_NAMED
} story_end;

typedef enum story_call_state {
    STORY_CALL_NONE = 0,
    STORY_CALL_WAITS,
    STORY_CALL_LEFT
} story_call_state;

typedef struct story_pub {
    int64_t due_utc;
    uint32_t post;
    uint32_t target;
    story_end end;
    uint16_t operation;
    uint8_t channel;
    uint8_t is_online;
    uint8_t was_online;
    uint8_t is_changing;
} story_pub;

typedef struct story_call {
    story_call_state state;
    uint32_t number;
    uint32_t pub;
    uint16_t operation;
    uint8_t service;
} story_call;

typedef struct story_view {
    int64_t public_utc;
    uint32_t misses;
    uint32_t quiet_until_s;
    uint8_t is_on;
    uint8_t is_enabled;
    uint8_t is_by_hand;
    uint8_t service;
    uint8_t is_stopped;
    uint8_t has_public;
    uint8_t lost_its_key;
    uint8_t was_refused;
    uint8_t spell_left;
    uint8_t has_room_again;
} story_view;

typedef struct story_world {
    story_pub pubs[STORY_PUBS];
    story_call calls[STORY_CHANNELS + 1];
    story_view views[STORY_CHANNELS + 1];
    outcall_done last_done[STORY_CHANNELS + 1];
    outcall_done stray[STORY_CHANNELS + 1];
    story_move last_answer[STORY_CHANNELS + 1];
    int64_t base_s;
    int64_t ahead_s;
    uint64_t starts;
    uint64_t steps;
    uint32_t now_s;
    uint32_t last_tick_s;
    uint32_t wake_at_s;
    uint32_t pub_count;
    uint32_t next_post;
    story_rule broken;
    const char *how;
    bool is_told;
} story_world;

__attribute__((warn_unused_result)) story_world *story_now(void);
void story_open(void);
void story_wait(uint32_t seconds);
void story_settle(void);
void story_tell(bool is_told);
void story_note(const char *what, uint32_t channel, uint32_t number);
void story_break(story_rule rule, const char *how);
__attribute__((warn_unused_result)) const char *story_rule_name(story_rule rule);

void story_step(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) int64_t story_utc(void);
void story_hear_output(uint16_t kind, const unsigned char *payload, uint32_t bytes);
void story_judge_step(void);
void story_judge_rest(void);

__attribute__((warn_unused_result)) uint32_t story_find(const uint8_t pub_id[CHANNELS_ID_BYTES]);
__attribute__((warn_unused_result)) posting_book_pub *story_row(uint32_t pub);
__attribute__((warn_unused_result)) bool story_in_queue(uint32_t pub);
void story_make_id(uint8_t dest[CHANNELS_ID_BYTES], uint32_t number);
void story_far_makes(uint32_t pub);

#endif
