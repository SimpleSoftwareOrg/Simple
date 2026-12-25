#ifndef TOOLS_LANDWATCH_TESTS_LANDWATCH_KIT_H
#define TOOLS_LANDWATCH_TESTS_LANDWATCH_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/landwatch/landwatch.h"

typedef enum { LANDWATCH_KIT_OURS = 0, LANDWATCH_KIT_THEIRS, LANDWATCH_KIT_REASONS, LANDWATCH_KIT_FILES } landwatch_kit_file;

typedef struct landwatch_kit_told {
    uint32_t number;
    const char *word;
    uint32_t seconds;
    const char *check;
} landwatch_kit_told;

void landwatch_kit_begin(void);
void landwatch_kit_put(landwatch_kit_file file, core_str_t text);
void landwatch_kit_tree(landwatch_kit_file file, uint32_t number);
void landwatch_kit_line(landwatch_kit_file file, const landwatch_kit_told *told);
void landwatch_kit_greens(landwatch_kit_file file, uint32_t first, uint32_t last);
void landwatch_kit_reason(uint32_t number, const char *word, const char *sentence);
core_str_t landwatch_kit_text(landwatch_kit_file file);
landwatch_refusal landwatch_kit_read(landwatch *watch);
bool landwatch_kit_build(landwatch *watch);
void landwatch_kit_require(bool holds);

#endif
