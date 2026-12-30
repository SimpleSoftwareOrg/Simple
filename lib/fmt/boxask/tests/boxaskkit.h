#ifndef LIB_FMT_BOXASK_TESTS_BOXASKKIT_H
#define LIB_FMT_BOXASK_TESTS_BOXASKKIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/boxask/boxask.h"

enum { BOXASKKIT_TEXT = 4096 };

extern const char boxaskkit_ask[];
extern const char boxaskkit_policy[];
extern const char boxaskkit_image[];

__attribute__((warn_unused_result)) bool boxaskkit_with(char text[BOXASKKIT_TEXT], const char *sample, const char *old, const char *next);

#endif
