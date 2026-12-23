#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_TWINS_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_TWINS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"

enum {
    CLUB_LIFE_LAST_WEEK = 1,
    CLUB_LIFE_THIS_WEEK = 2,
    CLUB_LIFE_TWINS_VIBER = 2,
    CLUB_LIFE_TWINS_GOOGLE = 3,
    CLUB_LIFE_TWINS_FACEBOOK = 4,
    CLUB_LIFE_TWINS_INSTAGRAM = 5,
    CLUB_LIFE_TWINS_TELEGRAM = 10,
    CLUB_LIFE_TWINS_SOON_S = 120,
    CLUB_LIFE_TWINS_MINUTE_S = 60
};

extern const char club_life_twins_title[];

bool club_life_twins_open(uint8_t channel);
bool club_life_twins_both(void);
bool club_life_twins_last_week(void);
bool club_life_twins_plan(uint32_t number);
bool club_life_twins_plan_in(uint32_t number, uint32_t seconds);
bool club_life_twins_now(uint32_t number);
bool club_life_twins_draft(uint32_t number, const char *text);
bool club_life_twins_edit(uint32_t number, const char *text);
bool club_life_twins_again(uint32_t number, const char *text);
bool club_life_twins_cancel(uint32_t number);
bool club_life_twins_picture(uint32_t number, const char *picture);
bool club_life_twins_prefix(const char *prefix);
bool club_life_twins_move(uint32_t number);
bool club_life_twins_move_by(uint32_t number, uint32_t seconds);
int64_t club_life_twins_start(uint32_t number);
bool club_life_twins_rename(uint32_t number);
uint32_t club_life_twins_text(const char *words);
bool club_life_twins_id(uint32_t number, char post[CLUB_LIFE_POST_CHARS]);
bool club_life_twins_restart(void);
bool club_life_twins_switch(bool enabled);
bool club_life_twins_quiet(uint32_t seconds);
uint32_t club_life_twins_looks(void);
uint32_t club_life_twins_online(uint32_t number);
void club_life_twins_by_hand(uint32_t number);
uint32_t club_life_twins_message(uint32_t number);
bool club_life_twins_remove(const char *message);
void club_life_twins_told(const char *hours, const char *title);
bool club_life_twins_is_as_told(const char *words);
bool club_life_twins_correct(uint32_t number, const char *text);
bool club_life_twins_correct_named(const char *message, const char *text);
bool club_life_twins_has_old_title(uint32_t number);
bool club_life_twins_show(uint32_t number, const char *words);
uint32_t club_life_twins_rows(const char *list, const char *words);
bool club_life_twins_calm(void);
void club_life_twins_well(void);
void club_life_twins_refuse_deletes(bool refuse);

#endif
