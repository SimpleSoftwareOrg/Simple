#ifndef SYSTEMS_POSTING_SYSTEM_CHAN_SYNC_STORIES_TESTS_STORY_ANSWERS_H
#define SYSTEMS_POSTING_SYSTEM_CHAN_SYNC_STORIES_TESTS_STORY_ANSWERS_H

#include <stdint.h>

#include "systems/posting/system/chan_sync_stories/tests/story_moves.h"

void story_leave(uint32_t channel);
void story_answer(story_move move, uint32_t channel);
void story_answer_spells(void);
void story_answer_twice(uint32_t channel);
void story_answer_late(uint32_t channel);
void story_restart(story_move move);

#endif
