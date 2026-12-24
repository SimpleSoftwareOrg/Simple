#ifndef SYSTEMS_POSTING_EDITORIAL_POST_STAND_POST_STAND_H
#define SYSTEMS_POSTING_EDITORIAL_POST_STAND_POST_STAND_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/post_step/post_step.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

typedef struct post_stand_source {
    pub_follow_facts facts;
    const posts_entry *entry;
    change_held_why held;
    uint8_t phase;
    bool is_outdated;
    bool is_not_found;
    bool lacks_part;
} post_stand_source;

typedef struct post_stand {
    const publications_record *message;
    const publications_record *record;
    post_step_facts facts;
} post_stand;

post_stand post_stand_of(const post_stand_source *source);

#endif
