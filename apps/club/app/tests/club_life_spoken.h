#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_SPOKEN_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_SPOKEN_H

#include <stdbool.h>
#include <stdint.h>

__attribute__((warn_unused_result)) bool club_life_spoken_do(uint32_t number, const char *sentence);
__attribute__((warn_unused_result)) bool club_life_spoken_alert(uint32_t number);
__attribute__((warn_unused_result)) bool club_life_spoken_alert_if_wrong(uint32_t number);
__attribute__((warn_unused_result)) bool club_life_spoken_waiting(uint32_t number);
__attribute__((warn_unused_result)) bool club_life_spoken_only_a_notice(void);
__attribute__((warn_unused_result)) bool club_life_spoken_all(uint32_t number, uint32_t turns, bool last_first);

#endif
