#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_TESTS_POSTS_HELPERS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_TESTS_POSTS_HELPERS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

extern posts_state test_state;

void test_reset(void);
void test_make_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number);
void test_set_image(char images[EDITORIAL_IMAGES_BYTES], uint8_t slot, const char *name);
__attribute__((warn_unused_result)) posts_draft_req test_draft_req(uint32_t number, uint32_t revision, uint8_t actor, const char *text);
__attribute__((warn_unused_result)) bool test_draft_hash(const posts_draft_req *request, uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool test_fold_draft(const posts_draft_req *request, int64_t time_us, uint64_t seq);
__attribute__((warn_unused_result)) bool test_fold_fixed(uint16_t kind, const void *body, uint32_t body_len, uint64_t seq);
__attribute__((warn_unused_result)) bool test_fold_note(uint16_t kind, const void *body, uint32_t body_len, const char *note);

__attribute__((warn_unused_result)) bool test_seed_state(uint32_t number, uint8_t target_state, int64_t time_us, uint64_t seq);
__attribute__((warn_unused_result)) bool test_approval_hash(const uint8_t content[EDITORIAL_HASH_BYTES], uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) posts_approve_req test_approve_req(uint32_t number, uint32_t revision, uint32_t person, uint16_t cut_mask);
__attribute__((warn_unused_result)) posts_reject_req test_reject_req(uint32_t number, uint32_t revision, uint8_t actor, const char *note);
__attribute__((warn_unused_result)) posts_withdraw_req test_withdraw_req(uint32_t number, uint32_t revision, uint8_t actor, const char *note);
__attribute__((warn_unused_result)) posts_stale_req test_stale_req(uint32_t number, uint32_t revision, uint8_t actor, uint8_t reason);
__attribute__((warn_unused_result)) posts_schedule_req test_schedule_req(uint32_t number, uint32_t revision, uint8_t actor, int64_t due_utc);

#endif
