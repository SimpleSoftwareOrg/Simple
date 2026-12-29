#ifndef APPS_CLUB_FACE_TESTS_FACE_POSTS_STAGE_H
#define APPS_CLUB_FACE_TESTS_FACE_POSTS_STAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { POSTS_STAGE_OWNER = 7, POSTS_STAGE_STATES = 14, POSTS_STAGE_HEX_BYTES = EDITORIAL_ID_BYTES * 2 + 1 };

bool face_posts_stage_begin(uint8_t role);
void face_posts_stage_no_approver(void);
void face_posts_stage_without(const char *state);
const void *face_posts_stage_state(void *context, const char *name, size_t bytes);
const char *face_posts_stage_hex(uint32_t place);
venue_people_people *face_posts_stage_people(void);

#endif
