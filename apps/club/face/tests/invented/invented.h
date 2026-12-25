#ifndef APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_H
#define APPS_CLUB_FACE_TESTS_INVENTED_INVENTED_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { INVENTED_PEOPLE = 6, INVENTED_ASKERS = 12, INVENTED_NOW_S = 1800045000 };
enum { INVENTED_OFFSET_S = 7200, INVENTED_DAY_OFFSET_MAX = 400, INVENTED_HOSTILES = 20 };

enum {
    INVENTED_AREA_GUESTS = 1,
    INVENTED_AREA_CONTACTS = 2,
    INVENTED_AREA_ROSTER = 3,
    INVENTED_AREA_PAY = 4,
    INVENTED_AREA_NIGHT = 5,
    INVENTED_AREA_BANK = 6,
    INVENTED_AREA_STOCK = 7,
    INVENTED_AREA_TILL = 8
};

enum { INVENTED_SEE = 1, INVENTED_CHANGE = 2 };

typedef enum invented_words { INVENTED_SHORT = 0, INVENTED_LONG, INVENTED_HOSTILE, INVENTED_EMPTY, INVENTED_FULL } invented_words;

typedef struct invented_right {
    uint16_t area;
    uint8_t level, reserved[5];
    int64_t until_utc;
} invented_right;

typedef struct invented_person {
    const char *kind, *name, *email, *door_token, *page_token;
    const invented_right *rights;
    uint32_t right_count;
} invented_person;

typedef struct invented_step {
    const char *token, *tool, *arguments;
} invented_step;

typedef struct invented_family {
    const char *name;
    const invented_step *steps;
    uint32_t step_count;
} invented_family;

extern const invented_person invented_people[INVENTED_ASKERS];
extern const invented_family *const invented_families[];

core_str_t invented_name(invented_words words);
core_str_t invented_word(invented_words words);
core_str_t invented_sentence(invented_words words, uint32_t bytes_max, core_buf_t *room);
core_str_t invented_hostile(uint32_t number, uint32_t bytes_max, core_buf_t *room);
core_str_t invented_day(int64_t base_night_s, int32_t offset, core_buf_t *room);
#endif
