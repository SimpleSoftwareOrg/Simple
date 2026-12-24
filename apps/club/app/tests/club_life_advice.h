#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_ADVICE_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_ADVICE_H

#include <stdbool.h>
#include <stdint.h>

enum { CLUB_LIFE_ADVICE_BYTES = 1536 };

bool club_life_advice_row(uint32_t index, char row[CLUB_LIFE_ADVICE_BYTES]);
bool club_life_advice_only(const char *const *kinds, uint32_t count);
bool club_life_advice_names(uint32_t number);
bool club_life_advice_follow(const char *row);
bool club_life_advice_settle(uint32_t number, const char *outcome, const char *more);
bool club_life_advice_settle_pub(const char *pub, const char *outcome);
bool club_life_advice_answer(const char *outcome);
void club_life_advice_wants(bool online);
uint32_t club_life_advice_open(void);
uint32_t club_life_advice_left(void);
bool club_life_advice_follow_all(uint32_t steps, bool last_first);

#endif
