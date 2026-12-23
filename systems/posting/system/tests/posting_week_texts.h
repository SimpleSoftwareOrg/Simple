#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WEEK_TEXTS_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_WEEK_TEXTS_H

#include <stdint.h>

enum {
    POSTING_WEEK_EVENTS = 5,
    POSTING_WEEK_MOVED = 1,
    POSTING_WEEK_RENAMED = 2,
    POSTING_WEEK_CANCELLED = 4,
    POSTING_WEEK_OFFSET_S = 7200
};

enum {
    POSTING_WEEK_FORM_PARTS = 38,
    POSTING_WEEK_FORM_DATE_STYLE = 0,
    POSTING_WEEK_FORM_IMAGE_MAX = 1,
    POSTING_WEEK_FORM_TEXT_MAX = 1500
};

typedef struct posting_week_event {
    const char *name;
    const char *short_bg;
    const char *short_en;
    const char *dress_bg;
    const char *dress_en;
    const char *picture;
    int64_t start_utc;
    int64_t end_utc;
    const char *text;
} posting_week_event;

extern const char posting_week_lang_one[];
extern const char posting_week_lang_two[];
extern const char posting_week_variant[];

extern const posting_week_event posting_week_events[POSTING_WEEK_EVENTS];
extern const posting_week_event posting_week_moved;
extern const posting_week_event posting_week_renamed;

#endif
