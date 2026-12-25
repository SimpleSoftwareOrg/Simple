#ifndef TOOLS_WHATSHIPS_TESTS_WHATSHIPS_KIT_H
#define TOOLS_WHATSHIPS_TESTS_WHATSHIPS_KIT_H

#include "tools/whatships/whatships.h"

core_str_t whatships_kit_text(uint32_t place, const char *rows);
const whatships_change *whatships_kit_change(const char *before, const char *after);
int whatships_kit_answer(const char *before, const char *after, const whatships_limits *limits, const char **words);
const char *whatships_kit_written(const char *before, const char *after);

#endif
