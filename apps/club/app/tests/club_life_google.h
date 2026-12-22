#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_GOOGLE_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_GOOGLE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"

enum {
    CLUB_LIFE_GOOGLE_POSTS = 8,
    CLUB_LIFE_GOOGLE_BODY = 1024
};

typedef struct club_life_google_post {
    int64_t wall_s;
    char body[CLUB_LIFE_GOOGLE_BODY];
} club_life_google_post;

typedef struct club_life_google_far {
    uint32_t posts;
    uint32_t tokens;
    uint32_t others;
    uint16_t token_status;
    bool lose_posts;
    club_life_google_post made[CLUB_LIFE_GOOGLE_POSTS];
} club_life_google_far;

extern club_life_google_far club_life_google;
extern const char club_life_google_keys[];

bool club_life_google_serves(const https_exchange *call);
https_outcome club_life_google_answer(const https_exchange *call, https_reply *reply);
bool club_life_google_setup(void);

#endif
