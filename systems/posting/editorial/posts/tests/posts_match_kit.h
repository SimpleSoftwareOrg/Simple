#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_TESTS_POSTS_MATCH_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_TESTS_POSTS_MATCH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posts/tests/posts_helpers.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

typedef struct posts_match_refused {
    uint32_t posts;
    uint32_t content;
} posts_match_refused;

extern posting_content_state posts_match_content;

void posts_match_reset(void);
__attribute__((warn_unused_result)) posts_match_refused posts_match_fold(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) posts_match_refused posts_match_list(uint16_t kind, const pictures_kit_list *list);
__attribute__((warn_unused_result)) posts_match_refused posts_match_picture(uint32_t event_number, const char *address);
__attribute__((warn_unused_result)) bool posts_match_post(uint32_t post_number, uint32_t revision, uint32_t event_number, bool has_event);
__attribute__((warn_unused_result)) bool posts_match_same_hash(uint32_t post_number);
__attribute__((warn_unused_result)) bool posts_match_move(uint32_t post_number, uint8_t target);
__attribute__((warn_unused_result)) const posts_entry *posts_match_entry(uint32_t post_number);

#endif
