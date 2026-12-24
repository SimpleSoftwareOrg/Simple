#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_CHECKS_POSTS_CHECKS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_CHECKS_POSTS_CHECKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_approval/posting_content_digest.h"

enum {
    POSTS_NO_REASON = 0,
    POSTS_ACTOR_SYSTEM = 1,
    POSTS_ACTOR_PERSON = 2,
    POSTS_ACTOR_WORKER = 3,
    POSTS_HASH_V1 = 1,
    POSTS_HASH_V2 = 2,
    POSTS_HASH_V3 = 3
};

typedef posting_approval_content posts_content_ref;

bool posts_is_zero(const void *bytes, size_t len);
bool posts_valid_state(uint8_t state);
bool posts_valid_lang(const char lang[EDITORIAL_LANG_BYTES]);
bool posts_valid_image_char(unsigned char byte);
bool posts_valid_images(const char images[EDITORIAL_IMAGES_BYTES], uint8_t image_count);
bool posts_valid_draft_fields(const editorial_post_drafted *draft, const char *text, uint8_t *reason);
bool posts_reject_with(editorial_rejected *rejected, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason);
bool posts_content_hash(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]);
bool posts_content_hash_legacy(const posts_content_ref *content, uint8_t out[EDITORIAL_HASH_BYTES]);
bool posts_can_draft(uint8_t state, uint8_t actor);
bool posts_can_stale(uint8_t state, uint8_t actor);
bool posts_can_approve(uint8_t state, uint8_t actor);
bool posts_can_reject(uint8_t state, uint8_t actor);
bool posts_can_drop(uint8_t state, uint8_t actor);
bool posts_can_withdraw(uint8_t state, uint8_t actor);
bool posts_can_schedule(uint8_t state, uint8_t actor);
const char *posts_reason_text(uint8_t reason);
const char *posts_stale_text(uint8_t action, uint8_t state, uint8_t reason);
const char *posts_closed_text(uint8_t action, uint8_t state, uint8_t reason);

#endif
