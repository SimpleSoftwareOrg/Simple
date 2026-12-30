#ifndef SYSTEMS_POSTING_EDITORIAL_POST_MOVES_POST_MOVES_H
#define SYSTEMS_POSTING_EDITORIAL_POST_MOVES_POST_MOVES_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum post_moves_step {
    POST_MOVES_EDIT = 0,
    POST_MOVES_APPROVE = 1,
    POST_MOVES_SCHEDULE = 2,
    POST_MOVES_WRITE_AGAIN = 3,
    POST_MOVES_COMPOSE = 4,
    POST_MOVES_PUBLISH_EVENT = 5,
    POST_MOVES_WITHDRAW = 6,
    POST_MOVES_REJECT = 7,
    POST_MOVES_REPLACE = 8,
    POST_MOVES_LEAVE = 9,
    POST_MOVES_STEPS = 10
} post_moves_step;

__attribute__((warn_unused_result)) bool post_moves_is_online(const posting_content_approval *found);
__attribute__((warn_unused_result)) post_moves_step post_moves_named(const posting_content_approval *found, uint8_t post_state);

#endif
