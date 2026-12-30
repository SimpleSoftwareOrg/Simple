#ifndef APPS_CLUB_FACE_SYSTEM_SRC_SYSTEM_CARD_INTERNAL_H
#define APPS_CLUB_FACE_SYSTEM_SRC_SYSTEM_CARD_INTERNAL_H

#include "apps/club/face/system/system_card.h"

enum { CARD_ALARM = 2, CARD_PAST = 3, CARD_DAY = 2, CARD_PART = 3, CARD_SLOW = 4, CARD_SERVICE = 2, CARD_TABLE = 3 };

enum { CARD_KEY_ID = 1, CARD_KEY_SINCE, CARD_KEY_AWAY, CARD_KEY_OPEN };

enum { CARD_KEY_RULE = 2, CARD_KEY_VALUE, CARD_KEY_LIMIT, CARD_KEY_SUBJECT, CARD_KEY_THING, CARD_KEY_BEGAN, CARD_KEY_ENDED };

enum { CARD_KEY_COUNT = 2, CARD_KEY_FAILED, CARD_KEY_TYPICAL, CARD_KEY_MOST, CARD_KEY_STATE };

enum { CARD_KEY_DAY = 2, CARD_KEY_DAY_STATE, CARD_KEY_DAY_COUNT, CARD_KEY_DAY_MOST, CARD_KEY_DAY_GROWN };

enum { CARD_KEY_PART = 2, CARD_KEY_SHARE };

enum { CARD_KEY_KIND = 2, CARD_KEY_NAME, CARD_KEY_TITLE, CARD_KEY_TIMES, CARD_KEY_WORST };

enum { CARD_KEY_HOUR_MS = 2, CARD_KEY_DAY_MS, CARD_KEY_WORST_MS };

enum { CARD_KEY_SERVICE = 2, CARD_KEY_ANSWER, CARD_KEY_ANSWERED, CARD_KEY_SILENT };

enum { CARD_KEY_FILE = 2, CARD_KEY_GROWN, CARD_KEY_COUNTED, CARD_KEY_TABLES };

enum { CARD_KEY_TABLE_THING = 2, CARD_KEY_TABLE_NAME, CARD_KEY_USED, CARD_KEY_PLACES, CARD_KEY_PERCENT };

#define CARD_RULES "slow turn outside offline growth room failed"
#define CARD_DAY_STATES "whole part unknown"
#define CARD_THINGS                                                                                                                                 \
    "other posts publications drafts contents events series menu shifts recipes products categories articles feedback people notices invoices "      \
    "bank_lines nights screens reservations"

#endif
