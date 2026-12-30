#ifndef APPS_CLUB_CLUBD_TESTS_PAGE_PRESS_ASK_SHEET_KIT_H
#define APPS_CLUB_CLUBD_TESTS_PAGE_PRESS_ASK_SHEET_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/tests/page_press_ask_kit.h"

enum {
    SHEET_KIT_LINES_BYTES = 16384,
    SHEET_KIT_SHOW_BYTES = 16384,
    SHEET_KIT_ANSWER_BYTES = 65536,
    SHEET_KIT_ARGS_BYTES = 4096,
    SHEET_KIT_HOUR_MS = 3600000,
    SHEET_KIT_TWO_MINUTES_MS = 120000
};

typedef struct sheet_kit_feed {
    const char *from;
    const char *other;
    const char *variant;
    const char *path;
} sheet_kit_feed;

extern sheet_kit_feed sheet_kit_feed_now;
extern char sheet_kit_show[SHEET_KIT_SHOW_BYTES];
extern char sheet_kit_lines[SHEET_KIT_LINES_BYTES];
extern char sheet_kit_answer[SHEET_KIT_ANSWER_BYTES];
extern char sheet_kit_hash[PAGE_ASK_HASH_HEX + 1];

__attribute__((warn_unused_result)) bool clubd_sheet_kit_start(void);
__attribute__((warn_unused_result)) bool sheet_kit_start_bare(void);
__attribute__((warn_unused_result)) bool sheet_kit_call(const char *words);
__attribute__((warn_unused_result)) bool sheet_kit_on_post(const char *action, const char *post, const char *more);
__attribute__((warn_unused_result)) bool sheet_kit_run(uint64_t milliseconds);
__attribute__((warn_unused_result)) bool sheet_kit_show_post(const char *post);
__attribute__((warn_unused_result)) bool sheet_kit_find(const char *title, char out_id[POSTS_KIT_DIGITS + 1]);
__attribute__((warn_unused_result)) bool sheet_kit_switch_on(void);
__attribute__((warn_unused_result)) bool sheet_kit_event(char out_id[POSTS_KIT_DIGITS + 1]);
__attribute__((warn_unused_result)) bool sheet_kit_compose(const char *key, const char *text, char out_id[POSTS_KIT_DIGITS + 1]);
__attribute__((warn_unused_result)) bool sheet_kit_approve(const char *post);
__attribute__((warn_unused_result)) bool sheet_kit_ask(const char *post);
__attribute__((warn_unused_result)) bool sheet_kit_ask_seen(const char *post, const char *seen);
__attribute__((warn_unused_result)) bool sheet_kit_live_correction(char out_id[POSTS_KIT_DIGITS + 1]);

#endif
