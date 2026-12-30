#ifndef APPS_CLUB_APP_TESTS_CLUB_LIFE_KIT_H
#define APPS_CLUB_APP_TESTS_CLUB_LIFE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"

enum {
    CLUB_LIFE_HOUR_S = 3600,
    CLUB_LIFE_DAY_S = 86400,
    CLUB_LIFE_SETUP_CALLS = 18,
    CLUB_LIFE_POST_CHARS = 33,
    CLUB_LIFE_BODY_BYTES = 2048,
    CLUB_LIFE_ASKED_BYTES = 512,
    CLUB_LIFE_ASKED = 24
};

enum {
    CLUB_LIFE_HAS_NOTHING = 0,
    CLUB_LIFE_HAS_KEY = 1,
    CLUB_LIFE_HAS_CALENDAR = 2,
    CLUB_LIFE_HAS_PICTURES = 4,
    CLUB_LIFE_HAS_NEW_PICTURES = 8,
    CLUB_LIFE_HAS_GOOGLE = 16,
    CLUB_LIFE_HAS_FACEBOOK = 32,
    CLUB_LIFE_HAS_HANDS = 64
};

typedef enum club_life_side {
    CLUB_LIFE_SIDE_WELL = 0,
    CLUB_LIFE_SIDE_401,
    CLUB_LIFE_SIDE_403,
    CLUB_LIFE_SIDE_503,
    CLUB_LIFE_SIDE_LOST,
    CLUB_LIFE_SIDE_NO_CHAT,
    CLUB_LIFE_SIDE_NO_RIGHTS,
    CLUB_LIFE_SIDE_NO_SUCH_BOT,
    CLUB_LIFE_SIDE_BAD_TEXT,
    CLUB_LIFE_SIDE_429,
    CLUB_LIFE_SIDE_429_WAIT,
    CLUB_LIFE_SIDE_503_SENT,
    CLUB_LIFE_SIDE_LOST_BEFORE,
    CLUB_LIFE_SIDE_CUT,
    CLUB_LIFE_SIDE_TOO_LARGE,
    CLUB_LIFE_SIDE_413
} club_life_side;

typedef struct club_life_asked {
    int64_t wall_ms;
    int64_t true_ms;
    club_life_side answer;
    bool online;
    char body[CLUB_LIFE_ASKED_BYTES];
} club_life_asked;

typedef struct club_life_far {
    club_life_side side;
    uint32_t sends;
    uint32_t deletes;
    uint32_t edits;
    uint32_t polls;
    uint32_t others;
    char body[CLUB_LIFE_BODY_BYTES];
    club_life_asked asked[CLUB_LIFE_ASKED];
    bool refuse_deletes;
} club_life_far;

typedef struct club_life_log {
    const unsigned char *bytes;
    size_t count;
    int64_t wall_s;
} club_life_log;

extern club_life_far club_life_telegram;

__attribute__((warn_unused_result)) uint32_t club_life_telegram_online(const char *words);
__attribute__((warn_unused_result)) uint32_t club_life_telegram_number(const char *words);
void club_life_telegram_by_hand(const char *words);

__attribute__((warn_unused_result)) bool club_life_start(uint32_t has);
__attribute__((warn_unused_result)) bool club_life_start_on(const club_life_log *log, uint32_t has);
__attribute__((warn_unused_result)) bool club_life_restart(uint32_t has);
__attribute__((warn_unused_result)) bool club_life_pass(uint64_t seconds);
__attribute__((warn_unused_result)) int64_t club_life_wall(void);
__attribute__((warn_unused_result)) int64_t club_life_true_ms(void);

void club_life_be(const char *caller);
__attribute__((warn_unused_result)) bool club_life_call(const char *tool, const char *arguments);
__attribute__((warn_unused_result)) bool club_life_call_once(const char *tool, const char *arguments);
__attribute__((warn_unused_result)) const char *club_life_reply(void);
__attribute__((warn_unused_result)) bool club_life_told(const char *arguments, const char *words);
__attribute__((warn_unused_result)) bool club_life_list_count(const char *list, const char *words, uint32_t *count);

__attribute__((warn_unused_result)) bool club_life_setup(uint32_t number);
__attribute__((warn_unused_result)) bool club_life_switch(bool enabled);
__attribute__((warn_unused_result)) bool club_life_compose(const char *key, uint32_t start_s, char post[CLUB_LIFE_POST_CHARS]);
__attribute__((warn_unused_result)) bool club_life_event_post(uint32_t number, uint8_t channel, const char *lang, char post[CLUB_LIFE_POST_CHARS]);
__attribute__((warn_unused_result)) bool club_life_approve(const char *post);
__attribute__((warn_unused_result)) bool club_life_schedule(const char *post, uint32_t after_s);
__attribute__((warn_unused_result)) bool club_life_schedule_at(const char *post, int64_t due_utc);
__attribute__((warn_unused_result)) bool club_life_withdraw(const char *post);
__attribute__((warn_unused_result)) bool club_life_show(const char *post);

#endif
