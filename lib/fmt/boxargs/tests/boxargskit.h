#ifndef LIB_FMT_BOXARGS_TESTS_BOXARGSKIT_H
#define LIB_FMT_BOXARGS_TESTS_BOXARGSKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/boxargs/boxargs.h"

enum { BOXARGSKIT_TEXT = 4096 };

void boxargskit_script(boxargs *box);
void boxargskit_step(boxargs *box);
void boxargskit_bare(boxargs *box);
void boxargskit_turn(boxargs *box);
__attribute__((warn_unused_result)) size_t boxargskit_find(const boxargs_list *list, const char *option);
__attribute__((warn_unused_result)) bool boxargskit_is_sealed(const boxargs_list *list, size_t *mounts);
__attribute__((warn_unused_result)) const char *boxargskit_lines(char text[BOXARGSKIT_TEXT], const boxargs_list *list);

#endif
