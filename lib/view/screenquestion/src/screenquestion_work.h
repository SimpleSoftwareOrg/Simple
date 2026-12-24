#ifndef LIB_VIEW_SCREENQUESTION_SRC_SCREENQUESTION_WORK_H
#define LIB_VIEW_SCREENQUESTION_SRC_SCREENQUESTION_WORK_H

#include "lib/view/screenquestion/screenquestion.h"

enum { ASK_SAYS_MAX = 40, ASK_WORDS_BYTES = 8192, ASK_TEXT_BYTES = 8192 };

typedef struct ask_fact {
    const char *label;
    const char *none;
} ask_fact;

typedef struct ask_deed {
    const char *head;
    const char *closed;
    const char *yes;
    const char *does;
    const char *picture;
    const char *way;
    const char *waits;
    const char *who;
    const char *nobody;
    uint32_t needs;
    uint8_t reserved[4];
} ask_deed;

typedef struct ask_work {
    const screenquestion *asks;
    const ask_deed *deed;
    screenquestion_asked *asked;
    core_buf_t *out;
    char *bytes;
    core_buf_t words;
    core_buf_t room;
    screenframe_part text;
    core_str_t says[ASK_SAYS_MAX];
    core_str_t waits;
    uint32_t say_count;
    uint32_t sound;
    uint32_t filled;
    uint32_t bound;
    bool judges;
    bool yes;
    bool bare;
    bool full;
    uint8_t reserved[4];
} ask_work;

bool ask_hex(core_str_t text, size_t letters);
const ask_deed *ask_deed_of(uint8_t deed);
const ask_fact *ask_fact_of(uint32_t item);
bool ask_needs(const ask_work *work, uint32_t item);
bool ask_sound(const ask_work *work, uint32_t item);
bool ask_open(const ask_work *work);
bool ask_waits(const ask_work *work);
bool ask_offers_next(const ask_work *work);
core_str_t ask_words(ask_work *work, const char *pattern, core_str_t name);
void ask_say(ask_work *work, const char *pattern, core_str_t name);
void ask_no(ask_work *work, screenquestion_no why, const char *pattern, core_str_t name);
void ask_judge(ask_work *work);
void ask_data(ask_work *work);
void ask_parts(ask_work *work);

#endif
