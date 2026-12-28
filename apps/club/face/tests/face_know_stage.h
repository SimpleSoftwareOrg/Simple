#ifndef APPS_CLUB_FACE_TESTS_FACE_KNOW_STAGE_H
#define APPS_CLUB_FACE_TESTS_FACE_KNOW_STAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/face_day_stage.h"
#include "apps/club/face/tests/invented/invented_knowhow.h"

enum { KNOW_STAGE_STAFF = 1, KNOW_STAGE_READ = 2, KNOW_STAGE_OWNER = 3, KNOW_STAGE_REMOVED = 5, KNOW_STAGE_UNKNOWN = 6 };

bool face_know_stage_begin(face_day_stage *stage, invented_words words);
bool face_know_stage_article(uint32_t article, const char *title, const char *body);
bool face_know_stage_read(uint32_t article, uint32_t person);
bool face_know_stage_archive(uint32_t article);
bool face_know_stage_require_all(uint32_t article);
bool face_know_stage_set_time(uint32_t article, int64_t changed_us);
bool face_know_stage_set_plain_empty(uint32_t article);
void face_know_stage_lose_text(uint32_t article);

#endif
