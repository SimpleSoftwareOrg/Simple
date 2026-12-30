#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_TESTS_POSTS_ROWS_KIT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_TESTS_POSTS_ROWS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posts/tests/posts_helpers.h"

void posts_rows_set_source(uint64_t source_seq);
__attribute__((warn_unused_result)) calendar_event_set posts_rows_event(uint32_t number, int64_t end_utc);
__attribute__((warn_unused_result)) bool posts_rows_fold_event(const calendar_event_set *event, int64_t now_utc);
__attribute__((warn_unused_result)) bool posts_rows_event_at(uint32_t number, int64_t end_utc, int64_t now_utc);
__attribute__((warn_unused_result)) bool posts_rows_image_at(uint32_t number, int64_t now_utc);
__attribute__((warn_unused_result)) bool posts_rows_post(uint32_t post_number, uint32_t event_number, int64_t start_utc);
__attribute__((warn_unused_result)) const posts_event_images *posts_rows_find(uint32_t number);
__attribute__((warn_unused_result)) uint32_t posts_rows_held(uint32_t first, uint32_t last);

#endif
