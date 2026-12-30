#ifndef LIB_FMT_BOXORDER_BOXORDER_H
#define LIB_FMT_BOXORDER_BOXORDER_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/fmt/attemptfile/attemptfile.h"

enum { BOXORDER_BYTES = 16384, BOXORDER_TEXT_BYTES = 16385, BOXORDER_NAME_BYTES = 52 };

enum { BOXORDER_ENVIRONMENT = 32, BOXORDER_ARGUMENTS = 96, BOXORDER_CLEAR = 16 };

typedef enum boxorder_file { BOXORDER_ORDER = 0, BOXORDER_HOLD, BOXORDER_OUTPUT, BOXORDER_ERRORS, BOXORDER_STOP } boxorder_file;

typedef struct boxorder {
    char *cwd;
    char *environment[BOXORDER_ENVIRONMENT + 1];
    char *arguments[BOXORDER_ARGUMENTS + 1];
    char *clear[BOXORDER_CLEAR + 1];
} boxorder;

__attribute__((warn_unused_result)) bool boxorder_read(boxorder *order, char store[BOXORDER_BYTES], core_str_t text);
__attribute__((warn_unused_result)) size_t boxorder_write(char text[BOXORDER_TEXT_BYTES], const boxorder *order);
__attribute__((warn_unused_result)) bool boxorder_name(char name[BOXORDER_NAME_BYTES], const attemptfile_key *key, boxorder_file file);

#endif
