#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_SENT_SAME_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_TESTS_POSTING_VIEW_SENT_SAME_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

enum {
    SENT_SAME_NOW = 1800000000,
    SENT_SAME_DAY = 86400,
    SENT_SAME_STATES = 30,
    SENT_SAME_CHANNELS = 3,
    SENT_SAME_MAX_POSTS = 32,
    SENT_SAME_MAX_PUBS = 96
};

enum {
    SENT_SAME_EVENT_AHEAD = 1,
    SENT_SAME_EVENT_RUNNING = 2,
    SENT_SAME_EVENT_OVER = 3,
    SENT_SAME_EVENT_MOVED = 4,
    SENT_SAME_EVENT_REMOVED = 5,
    SENT_SAME_EVENT_NO_END = 6,
    SENT_SAME_EVENT_NONE = 7
};

typedef struct sent_same_random {
    uint32_t value;
} sent_same_random;

typedef struct sent_same_post_spec {
    uint8_t post_state;
    uint8_t channel;
    uint8_t event_mode;
    uint8_t reserved;
    uint32_t revision;
    uint32_t wanted_revision;
} sent_same_post_spec;

typedef struct sent_same_pub_spec {
    uint32_t post_number;
    uint32_t revision;
    uint8_t channel;
    uint8_t pub_state;
    uint8_t reason;
    uint8_t reserved;
} sent_same_pub_spec;

typedef struct sent_same_alert_spec {
    uint8_t kind;
    uint8_t channel;
    uint8_t reason;
    uint8_t active;
    uint32_t post_number;
    uint32_t subject_number;
    uint8_t subject_pub;
    uint8_t reserved[3];
} sent_same_alert_spec;

typedef struct sent_same_state {
    posting_view_bench bench;
    posting_view_order order;
    posting_view_facts facts;
    sent_same_random random;
    uint32_t posts;
    uint32_t pubs;
    uint32_t alerts;
    uint32_t actions;
    uint32_t marks;
} sent_same_state;

void sent_same_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number);
__attribute__((warn_unused_result)) uint32_t sent_same_next(sent_same_random *random);
__attribute__((warn_unused_result)) uint8_t sent_same_byte(size_t value);
__attribute__((warn_unused_result)) uint16_t sent_same_short(uint32_t value);
__attribute__((warn_unused_result)) uint32_t sent_same_below(sent_same_random *random, uint32_t limit);
__attribute__((warn_unused_result)) bool sent_same_open(sent_same_state *state, uint32_t seed);
void sent_same_reset(sent_same_state *state);
__attribute__((warn_unused_result)) uint32_t sent_same_add_post(sent_same_state *state, const sent_same_post_spec *spec);
__attribute__((warn_unused_result)) uint32_t sent_same_add_pub(sent_same_state *state, const sent_same_pub_spec *spec);
void sent_same_content_mismatch(sent_same_state *state, uint32_t pub_slot, uint8_t content_state, uint8_t deletion);
void sent_same_finish_content(sent_same_state *state);
void sent_same_add_alert(sent_same_state *state, const sent_same_alert_spec *spec);
void sent_same_add_follow_action(sent_same_state *state, uint32_t pub_slot, uint8_t channel, uint8_t status);
void sent_same_add_follow_mark(sent_same_state *state, uint32_t pub_slot, uint8_t channel, uint8_t mark_state);
void sent_same_add_quiet_today(sent_same_state *state);
void sent_same_add_plan(uint32_t post_number, uint8_t channel, uint32_t revision, uint8_t fired);
void sent_same_set_place(sent_same_state *state, uint8_t channel, bool present);
void sent_same_disable_channel(sent_same_state *state, uint8_t channel);
void sent_same_manual_channel(sent_same_state *state, uint8_t channel);
void sent_same_seed_state(sent_same_state *state);
void sent_same_part_books(sent_same_state *state);
void sent_same_invalidate_approval(sent_same_state *state, uint32_t post_slot);

#endif
