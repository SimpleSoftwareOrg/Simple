#ifndef SYSTEMS_POSTING_EDITORIAL_NEEDS_YOU_NEEDS_YOU_H
#define SYSTEMS_POSTING_EDITORIAL_NEEDS_YOU_NEEDS_YOU_H

#include <stdint.h>

#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

enum {
    NEEDS_YOU_SOON_S = 7200,
    NEEDS_YOU_FIRST_NONE = 0,
    NEEDS_YOU_FIRST_POST = 1,
    NEEDS_YOU_FIRST_CHANNEL = 2
};

typedef struct needs_you_room {
    rules_state plan_room;
    uint8_t post_flags[POSTS_CAP];
} needs_you_room;

typedef struct needs_you_facts {
    const posting_view_facts *view;
    const posting_ask_access *access;
    needs_you_room *room;
} needs_you_facts;

typedef struct needs_you_out {
    uint32_t total;
    uint32_t soon;
    uint32_t missed;
    uint8_t first_kind;
    uint8_t first_channel;
    uint8_t first_is_soon;
    uint8_t reserved;
    int64_t first_utc;
    uint8_t first_post[EDITORIAL_ID_BYTES];
    uint32_t alert_steps;
    uint32_t post_steps;
    uint32_t pub_steps;
    uint32_t reserved_tail;
} needs_you_out;

_Static_assert(sizeof(needs_you_out) == 56, "needs_you_out is 56 bytes");

void needs_you_count(const needs_you_facts *facts, uint32_t person, needs_you_out *out);
void needs_you_say(const needs_you_out *out, const posting_when_moment *moment, posting_view_buf *text);

#endif
