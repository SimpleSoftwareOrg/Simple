#ifndef APPS_CLUB_FACE_LEAD_LEAD_H
#define APPS_CLUB_FACE_LEAD_LEAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    LEAD_EVENTS_MAX = 8,
    LEAD_NO_EVENT = UINT8_MAX,
    LEAD_NAME_BYTES = 200,
    LEAD_LINE_BYTES = 260
};

typedef enum lead_shift_state {
    LEAD_SHIFT_UNKNOWN = 0,
    LEAD_SHIFT_NONE = 1,
    LEAD_SHIFT_BEFORE = 2,
    LEAD_SHIFT_RUNNING = 3,
    LEAD_SHIFT_OVER = 4
} lead_shift_state;

typedef enum lead_result {
    LEAD_DONE = 0,
    LEAD_ERR_NULL = 1,
    LEAD_ERR_EVENTS = 2,
    LEAD_ERR_SHIFT_EVENT = 3,
    LEAD_ERR_UTF8 = 4
} lead_result;

typedef struct lead_event {
    core_str_t name;
    core_str_t from;
    core_str_t until;
    bool is_running;
    bool is_over;
    uint8_t reserved[6];
} lead_event;

typedef struct lead_shift {
    core_str_t place;
    core_str_t from;
    core_str_t until;
    uint8_t state;
    uint8_t event;
    uint8_t reserved[6];
} lead_shift;

typedef struct lead_next {
    core_str_t name;
    core_str_t day_words;
} lead_next;

typedef struct lead_facts {
    lead_event events[LEAD_EVENTS_MAX];
    lead_shift shift;
    lead_next next;
    uint32_t count;
    uint32_t events_left;
    bool events_known;
    uint8_t reserved[7];
} lead_facts;

typedef struct lead_words {
    char name[LEAD_NAME_BYTES];
    char first[LEAD_LINE_BYTES];
    char second[LEAD_LINE_BYTES];
    uint8_t event;
    uint8_t reserved[3];
    lead_result result;
} lead_words;

typedef bool (*lead_event_reader)(const void *context, uint32_t index, lead_event *event);

typedef struct lead_input {
    lead_event_reader read_event;
    const void *context;
    lead_shift shift;
    lead_next next;
    uint32_t count;
    uint32_t events_left;
    bool events_known;
    uint8_t reserved[7];
} lead_input;

typedef struct lead_output {
    char *name;
    size_t name_bytes;
    char *first;
    size_t first_bytes;
    char *second;
    size_t second_bytes;
    uint8_t event;
    uint8_t reserved[3];
    lead_result result;
} lead_output;

lead_result lead_write(const lead_facts *facts, lead_words *words);
lead_result lead_write_into(const lead_input *input, lead_output *output);

#endif
