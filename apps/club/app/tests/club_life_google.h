#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_GOOGLE_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_GOOGLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"

enum {
    CLUB_LIFE_GOOGLE_POSTS = 8,
    CLUB_LIFE_GOOGLE_BODY = 4096,
    CLUB_LIFE_GOOGLE_PLACE = 96,
    CLUB_LIFE_GOOGLE_ALL = 1000
};

typedef struct club_life_google_post {
    int64_t wall_s;
    const char *state;
    bool gone;
    char place[CLUB_LIFE_GOOGLE_PLACE];
    char body[CLUB_LIFE_GOOGLE_BODY];
} club_life_google_post;

typedef struct club_life_google_far {
    uint32_t posts;
    uint32_t tokens;
    uint32_t others;
    uint16_t token_status;
    uint16_t lost_status;
    uint32_t lose_posts;
    uint32_t late_looks;
    uint16_t refuse_status;
    uint32_t retry_after_s;
    uint32_t refused;
    uint32_t not_reached;
    uint32_t cut_answers;
    uint32_t lose_changes;
    bool refuse_deletes;
    bool hides_by_name;
    uint16_t list_status;
    uint32_t lists;
    uint32_t behind_s;
    uint32_t edits;
    uint32_t deletes;
    const char *new_state;
    const char *foreign;
    club_life_google_post made[CLUB_LIFE_GOOGLE_POSTS];
} club_life_google_far;

extern club_life_google_far club_life_google;
extern const char club_life_google_keys[];

__attribute__((warn_unused_result)) bool club_life_google_serves(const https_exchange *call);
__attribute__((warn_unused_result)) https_outcome club_life_google_answer(const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) bool club_life_google_setup(void);
__attribute__((warn_unused_result)) uint32_t club_life_google_online(const char *words);
void club_life_google_by_hand(const char *words);
void club_life_google_time(int64_t wall_s, char *out, size_t room);

#endif
