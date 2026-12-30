#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_SHARED_REVIEWS_SHARED_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_SHARED_REVIEWS_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    REVIEWS_SHARED_SEGMENT_MAX = 128,
    REVIEWS_SHARED_PREFIX_MAX = 96,
    REVIEWS_SHARED_NUMBER_MAX = 32
};

typedef struct reviews_shared_target {
    core_str_t account;
    core_str_t location;
} reviews_shared_target;

__attribute__((warn_unused_result)) bool reviews_shared_number_ok(core_str_t number);
__attribute__((warn_unused_result)) bool reviews_shared_segment_ok(const char *bytes, size_t len);
__attribute__((warn_unused_result)) bool reviews_shared_name_id(reviews_shared_target target, core_str_t name,
                                                                char out_id[REVIEWS_SHARED_SEGMENT_MAX], uint16_t *out_len);
__attribute__((warn_unused_result)) bool reviews_shared_star_rating(core_str_t text, uint8_t *out_stars);

#endif
