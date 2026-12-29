#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_BEGUN_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_BEGUN_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_twins.h"

enum {
    CLUB_LIFE_BEGUN_BEFORE_S = -3600,
    CLUB_LIFE_BEGUN_AFTER_S = 7200,
    CLUB_LIFE_BEGUN_OVER_S = 36000,
    CLUB_LIFE_BEGUN_SETTLE_S = 2700
};

__attribute__((warn_unused_result)) bool club_life_begun_unsent(uint8_t channel);
__attribute__((warn_unused_result)) bool club_life_begun_live(uint8_t channel);
__attribute__((warn_unused_result)) bool club_life_begun_go_to(int32_t after_start_s);
__attribute__((warn_unused_result)) bool club_life_begun_reply_is_clean(void);
__attribute__((warn_unused_result)) bool club_life_begun_lists_are_clean(void);
__attribute__((warn_unused_result)) bool club_life_begun_settled(uint32_t online);
__attribute__((warn_unused_result)) uint32_t club_life_begun_edits(void);

#endif
