#ifndef SYSTEMS_POSTING_SHARED_POSTING_REFUSALS_TESTS_POSTING_REFUSALS_GUARD_H
#define SYSTEMS_POSTING_SHARED_POSTING_REFUSALS_TESTS_POSTING_REFUSALS_GUARD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

void posting_refusals_guard_text(uint16_t tool, core_str_t text);
__attribute__((warn_unused_result)) bool posting_refusals_guard_reply(uint16_t tool, const char *text, bool is_ok);

#endif
