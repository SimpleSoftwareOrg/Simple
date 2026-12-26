#ifndef TOOLS_LAKE_PLACEGROW_TESTS_PLACEGROW_KIT_H
#define TOOLS_LAKE_PLACEGROW_TESTS_PLACEGROW_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/placegrow/placegrow.h"

enum { PLACEGROW_KIT_OUT_BYTES = 131072 };

typedef struct placegrow_kit_out {
    char text[PLACEGROW_KIT_OUT_BYTES];
    size_t length;
    size_t limit;
} placegrow_kit_out;

placereplay_input *placegrow_kit_load(const char *machines_text, const char *classes_text, const char *jobs_text, uint32_t seeds);
placereplay_machines *placegrow_kit_machines(const char *machines_text);
placegrow_choices *placegrow_kit_choices(void);
placegrow *placegrow_kit_work(void);
placereplay_out placegrow_kit_writer(placegrow_kit_out *buffer);
void placegrow_kit_require(bool holds);
bool placegrow_kit_find_verdict(const placegrow_choices *choices, const placegrow *work, const char *name,
                                placegrow_verdict *verdict);
const placegrow_row *placegrow_kit_find_row(const placegrow_choices *choices, const placegrow *work, const char *name,
                                            uint32_t load_index);

#endif
