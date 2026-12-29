#ifndef SYSTEMS_POSTING_EDITORIAL_POST_STAND_POST_STAND_H
#define SYSTEMS_POSTING_EDITORIAL_POST_STAND_POST_STAND_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/post_step/post_step.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book_list.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct post_stand_source {
    const pub_follow_state *follow;
    const posting_content_state *content;
    const posts_entry *entry;
    pub_follow_list pubs;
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

__attribute__((warn_unused_result)) post_stand post_stand_of(const post_stand_source *source);

#endif
