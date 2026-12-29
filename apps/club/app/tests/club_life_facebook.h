#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_FACEBOOK_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_FACEBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"

enum {
    CLUB_LIFE_FACEBOOK_POSTS = 16,
    CLUB_LIFE_FACEBOOK_TEXT = 1024,
    CLUB_LIFE_FACEBOOK_PAGE = 24
};

typedef struct club_life_facebook_post {
    int64_t wall_s;
    bool photo;
    bool gone;
    char page[CLUB_LIFE_FACEBOOK_PAGE];
    char text[CLUB_LIFE_FACEBOOK_TEXT];
} club_life_facebook_post;

typedef struct club_life_facebook_far {
    uint32_t posts;
    uint32_t edits;
    uint32_t deletes;
    uint32_t looks;
    uint32_t lose_posts;
    uint32_t lose_changes;
    bool refuse_deletes;
    uint32_t not_reached;
    uint32_t late_looks;
    club_life_facebook_post made[CLUB_LIFE_FACEBOOK_POSTS];
} club_life_facebook_far;

extern club_life_facebook_far club_life_facebook;
extern const char club_life_facebook_keys[];

__attribute__((warn_unused_result)) bool club_life_facebook_serves(const https_exchange *call);
__attribute__((warn_unused_result)) https_outcome club_life_facebook_answer(const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) bool club_life_facebook_setup(void);
__attribute__((warn_unused_result)) uint32_t club_life_facebook_online(const char *words);
void club_life_facebook_by_hand(const char *words);

#endif
