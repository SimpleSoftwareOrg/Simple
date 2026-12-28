#ifndef SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_STORIES_H
#define SYSTEMS_POSTING_SYSTEM_WALKS_TESTS_POSTING_SWITCH_SOURCE_STORIES_H

#include <stddef.h>
#include <stdint.h>

enum { SWITCH_STORIES_MAX = 768, SWITCH_STORY_BYTES = 64 };

uint32_t switch_stories_count(void);
const char *switch_stories_at(uint32_t index);
size_t switch_stories_prefix(const char *story);

#endif
