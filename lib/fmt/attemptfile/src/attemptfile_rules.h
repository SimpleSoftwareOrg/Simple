#ifndef LIB_FMT_ATTEMPTFILE_SRC_ATTEMPTFILE_RULES_H
#define LIB_FMT_ATTEMPTFILE_SRC_ATTEMPTFILE_RULES_H

#include <stdbool.h>

#include "lib/fmt/attemptfile/attemptfile.h"

__attribute__((warn_unused_result)) bool attemptfile_key_valid(const attemptfile_key *key);
__attribute__((warn_unused_result)) bool attemptfile_closed_valid(const attemptfile_closed *closed);

#endif
