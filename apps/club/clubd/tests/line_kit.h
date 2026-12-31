#ifndef APPS_CLUB_CLUBD_TESTS_LINE_KIT_H
#define APPS_CLUB_CLUBD_TESTS_LINE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/tests/page_kit.h"

enum { LINE_KIT_MARK_BYTES = 24, LINE_KIT_HEARD_BYTES = 16384, LINE_KIT_WAIT_MS = 2000 };

extern char line_kit_heard[LINE_KIT_HEARD_BYTES];

__attribute__((warn_unused_result)) bool line_kit_start(const root_config *root, const char *more);
__attribute__((warn_unused_result)) bool line_kit_live(char mark[LINE_KIT_MARK_BYTES]);
__attribute__((warn_unused_result)) bool line_kit_look(const char *address, const char *token_name, char mark[LINE_KIT_MARK_BYTES]);
__attribute__((warn_unused_result)) bool line_kit_open(const char *token_name, const char *held);
__attribute__((warn_unused_result)) bool line_kit_say(const char *text);
__attribute__((warn_unused_result)) bool line_kit_listen(uint64_t millis);
__attribute__((warn_unused_result)) bool line_kit_hears(const char *text);

#endif
