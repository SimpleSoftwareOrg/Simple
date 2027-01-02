#ifndef TOOLS_LAKE_PLACEREPLAY_TESTS_PLAY_KIT_H
#define TOOLS_LAKE_PLACEREPLAY_TESTS_PLAY_KIT_H

#include <stddef.h>
#include <stdint.h>

#include "tools/lake/placereplay/placereplay_play.h"

enum { KIT_WRITTEN_BYTES = 262144, KIT_KIND_IN_USE = 1, KIT_KIND_EVERY = 10 };

typedef struct kit_written {
    char text[KIT_WRITTEN_BYTES];
    size_t length;
    size_t limit;
} kit_written;

placereplay_input *kit_play_input(const char *job_rows, uint32_t copies, uint32_t seeds);
placereplay_input *kit_invented_day(uint32_t copies, uint32_t seeds);
placereplay_input *kit_many_kinds(uint32_t kinds);
placereplay *kit_work(void);
placereplay_out kit_out(kit_written *written);

#endif
