#ifndef APPS_CLUB_CLUBD_TESTS_POSTS_KIT_H
#define APPS_CLUB_CLUBD_TESTS_POSTS_KIT_H

#include <stdbool.h>

#include "apps/club/clubd/tests/page_kit.h"

enum { POSTS_KIT_DIGITS = 32, POSTS_KIT_POSTS = 5 };

typedef enum posts_kit_which {
    POSTS_KIT_WAITING = 0,
    POSTS_KIT_PLANNED = 1,
    POSTS_KIT_NOT_SENT = 2,
    POSTS_KIT_REFUSED = 3,
    POSTS_KIT_EMOJI = 4
} posts_kit_which;

extern const char *const posts_kit_texts[POSTS_KIT_POSTS];
extern char posts_kit_numbers[POSTS_KIT_POSTS][POSTS_KIT_DIGITS + 1];

__attribute__((warn_unused_result)) bool posts_kit_club(const char *more);
__attribute__((warn_unused_result)) bool posts_kit_open(uint32_t after_s);
__attribute__((warn_unused_result)) bool posts_kit_call(const char *words);
__attribute__((warn_unused_result)) bool posts_kit_run(uint32_t rounds, uint64_t round_ms);
__attribute__((warn_unused_result)) bool posts_kit_club_without_zone(const char *more);
__attribute__((warn_unused_result)) bool posts_kit_plan(posts_kit_which which, uint32_t after_s);
__attribute__((warn_unused_result)) bool posts_kit_role(const char *role);
__attribute__((warn_unused_result)) bool posts_kit_look(const char *address, const char *token);
__attribute__((warn_unused_result)) uint32_t posts_kit_rest(void);
__attribute__((warn_unused_result)) bool posts_kit_fact(const char *name, const char *value);
__attribute__((warn_unused_result)) bool posts_kit_fact_in(const char *name, const char *values);

__attribute__((warn_unused_result)) bool posts_kit_asks_openly(const char *words);
__attribute__((warn_unused_result)) bool posts_kit_only_looks(void);

void posts_kit_only_row(posts_kit_which which);

__attribute__((warn_unused_result)) bool posts_kit_fact_of(const char *number, const char *name, const char *value);
__attribute__((warn_unused_result)) bool posts_kit_look_at(posts_kit_which which, const char *token);

#endif
