#ifndef LIB_VIEW_SCREENQUESTION_SCREENQUESTION_H
#define LIB_VIEW_SCREENQUESTION_SCREENQUESTION_H

#include "lib/view/screenframe/screenframe.h"

enum {
    SCREENQUESTION_FACTS_MAX = 8,
    SCREENQUESTION_WARNINGS_MAX = 8,
    SCREENQUESTION_PICTURES_MAX = 4,
    SCREENQUESTION_NUMBER_LETTERS = 32,
    SCREENQUESTION_HASH_LETTERS = 64,
    SCREENQUESTION_PROOF_LETTERS = 32
};

typedef enum {
    SCREENQUESTION_GOES_TO = 0,
    SCREENQUESTION_GOES_OUT,
    SCREENQUESTION_EVENT,
    SCREENQUESTION_DAY,
    SCREENQUESTION_STARTS,
    SCREENQUESTION_PRICES,
    SCREENQUESTION_BUTTON,
    SCREENQUESTION_CHANNEL,
    SCREENQUESTION_TEXT,
    SCREENQUESTION_PICTURES,
    SCREENQUESTION_ITEMS
} screenquestion_item;

typedef enum {
    SCREENQUESTION_DEED_UNKNOWN = 0,
    SCREENQUESTION_DEED_NEW_POST,
    SCREENQUESTION_DEED_CHANGE,
    SCREENQUESTION_DEED_AFTER_OLD,
    SCREENQUESTION_DEED_SWITCH_OFF,
    SCREENQUESTION_DEED_COUNT
} screenquestion_deed;

typedef enum { SCREENQUESTION_FAILED = 0, SCREENQUESTION_NONE, SCREENQUESTION_THERE } screenquestion_state;

typedef enum {
    SCREENQUESTION_NO_RIGHT = 1,
    SCREENQUESTION_NO_PICTURE = 2,
    SCREENQUESTION_NO_TEXT = 4,
    SCREENQUESTION_NO_SIGNS = 8,
    SCREENQUESTION_NO_LINE = 16,
    SCREENQUESTION_NO_SAME_TEXT = 32,
    SCREENQUESTION_NO_LAST_PART = 64,
    SCREENQUESTION_NO_BUNDLE = 128,
    SCREENQUESTION_NO_ROOM = 256,
    SCREENQUESTION_NO_WHOLE = 512,
    SCREENQUESTION_NO_DEED = 1024,
    SCREENQUESTION_NO_FACT = 2048,
    SCREENQUESTION_NO_PROOF = 4096,
    SCREENQUESTION_NO_HIDDEN = 8192,
    SCREENQUESTION_NO_HASH = 16384
} screenquestion_no;

typedef struct screenquestion_fact {
    core_str_t words;
    uint8_t state;
    uint8_t reserved[7];
} screenquestion_fact;

typedef struct screenquestion {
    core_str_t shown;
    core_str_t person;
    core_str_t approvers;
    core_str_t number;
    core_str_t hash;
    core_str_t text;
    core_str_t left_out;
    screenquestion_fact facts[SCREENQUESTION_FACTS_MAX];
    const core_str_t *warnings;
    const core_str_t *pictures;
    screenframe_letters letters;
    uint32_t warning_count;
    uint32_t picture_count;
    uint32_t line;
    uint32_t part;
    uint8_t deed;
    uint8_t pictures_state;
    bool may;
    bool whole;
    uint8_t reserved[4];
} screenquestion;

typedef struct screenquestion_asked {
    uint32_t why;
    uint32_t part;
    uint32_t parts;
    bool offers_yes;
    uint8_t reserved[3];
} screenquestion_asked;

uint32_t screenquestion_needs(uint8_t deed);
bool screenquestion_write(core_buf_t *lines, screenquestion_asked *asked, const screenquestion *question, core_arena_t *arena);

#endif
