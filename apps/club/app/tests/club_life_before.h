#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_BEFORE_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_BEFORE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "apps/club/app/tests/club_life_kit.h"

enum {
    CLUB_LIFE_BEFORE_EVENTS = 4,
    CLUB_LIFE_BEFORE_POSTS = 8,
    CLUB_LIFE_BEFORE_KEY = 16,
    CLUB_LIFE_BEFORE_VERSION = 48
};

typedef enum club_life_was {
    CLUB_LIFE_WAS_LIVE = 0,
    CLUB_LIFE_WAS_PLANNED,
    CLUB_LIFE_WAS_APPROVED,
    CLUB_LIFE_WAS_STALE,
    CLUB_LIFE_WAS_DRAFT
} club_life_was;

typedef struct club_life_before_post {
    club_life_was was;
    int64_t due_utc;
    char post[CLUB_LIFE_POST_CHARS];
    char key[CLUB_LIFE_BEFORE_KEY];
} club_life_before_post;

typedef struct club_life_before {
    char version[CLUB_LIFE_BEFORE_VERSION];
    int64_t stopped_utc;
    uint32_t count;
    club_life_before_post posts[CLUB_LIFE_BEFORE_POSTS];
} club_life_before;

void club_life_before_world(uint32_t number);
__attribute__((warn_unused_result)) int64_t club_life_before_start(uint32_t number);
__attribute__((warn_unused_result)) bool club_life_before_play(club_life_before *before);
__attribute__((warn_unused_result)) bool club_life_before_write(const club_life_before *before, FILE *notes);
__attribute__((warn_unused_result)) bool club_life_before_read(core_str_t notes, club_life_before *before);
__attribute__((warn_unused_result)) bool club_life_before_open(club_life_before *before, uint32_t has, uint32_t down_s);

#endif
