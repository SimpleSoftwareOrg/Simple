#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_HANDS_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_HANDS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"

typedef struct club_life_hands_far {
    uint32_t posts;
    uint32_t refused_pictures;
    uint32_t refused_keys;
    bool refuse_pictures;
    bool refuse_key;
} club_life_hands_far;

extern club_life_hands_far club_life_hands;
extern const char club_life_hands_keys[];

__attribute__((warn_unused_result)) bool club_life_hands_viber(void);
__attribute__((warn_unused_result)) bool club_life_hands_instagram(void);
__attribute__((warn_unused_result)) bool club_life_hands_serves(const https_exchange *call);
__attribute__((warn_unused_result)) https_outcome club_life_hands_answer(const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) bool club_life_hands_refuses(const https_exchange *call);
__attribute__((warn_unused_result)) bool club_life_hands_key_is_refused(const https_exchange *call);
__attribute__((warn_unused_result)) https_outcome club_life_hands_refuse_key(const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) https_outcome club_life_hands_refuse(const https_exchange *call, https_reply *reply);

#endif
