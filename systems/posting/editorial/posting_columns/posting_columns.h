#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_COLUMNS_POSTING_COLUMNS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_COLUMNS_POSTING_COLUMNS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/face/face.h"
#include "lib/view/rows/rows.h"

enum {
    POSTING_COLUMNS_GROUPS = 21,
    POSTING_COLUMNS_STATE_COUNT = 26,
    POSTING_COLUMNS_SHAPE_WAITING = 2,
    POSTING_COLUMNS_SHAPE_SHOW = 3,
    POSTING_COLUMNS_SHAPE_PICTURE = 4,
    POSTING_COLUMNS_SHAPE_PLACE = 5,
    POSTING_COLUMNS_SHAPE_NOTE = 6,
    POSTING_COLUMNS_ID_BYTES = 16,
    POSTING_COLUMNS_ID_HEX_BYTES = 32,
    POSTING_COLUMNS_CHANNEL_BYTES = 32,
    POSTING_COLUMNS_BEGINNING_LETTERS = 120,
    POSTING_COLUMNS_BEGINNING_BYTES = 483,
    POSTING_COLUMNS_TEXT_MAX_BYTES = 8192,
    POSTING_COLUMNS_HASH_MAX_BYTES = 64
};

typedef enum {
    POSTING_COLUMNS_STATE_NONE = 0,
    POSTING_COLUMNS_STATE_NEEDS_YES = 1,
    POSTING_COLUMNS_STATE_TEXT_OLD = 2,
    POSTING_COLUMNS_STATE_WAITS_OTHERS = 3,
    POSTING_COLUMNS_STATE_PLANNED = 4,
    POSTING_COLUMNS_STATE_SENDING = 5,
    POSTING_COLUMNS_STATE_POSTED = 6,
    POSTING_COLUMNS_STATE_NOT_SURE = 7,
    POSTING_COLUMNS_STATE_NOT_SENT = 8,
    POSTING_COLUMNS_STATE_STOPPED = 9,
    POSTING_COLUMNS_STATE_TOO_LATE = 10,
    POSTING_COLUMNS_STATE_TAKEN_BACK = 11,
    POSTING_COLUMNS_STATE_BY_HAND = 12,
    POSTING_COLUMNS_STATE_NO_ADDRESS = 13,
    POSTING_COLUMNS_STATE_NEEDS_NEW_YES = 14,
    POSTING_COLUMNS_STATE_NO_TIME_YET = 15,
    POSTING_COLUMNS_STATE_HAS_BEGUN = 16,
    POSTING_COLUMNS_STATE_OUT_OF_DATE = 17,
    POSTING_COLUMNS_STATE_NO_TEXT = 18,
    POSTING_COLUMNS_STATE_WAITS = 19,
    POSTING_COLUMNS_STATE_SWITCHED_OFF = 20,
    POSTING_COLUMNS_STATE_QUIET_DAY = 21,
    POSTING_COLUMNS_STATE_GONE = 22,
    POSTING_COLUMNS_STATE_NEEDS_HELP = 23,
    POSTING_COLUMNS_STATE_STILL_ONLINE = 24,
    POSTING_COLUMNS_STATE_TOO_LONG = 25,
    POSTING_COLUMNS_STATE_NO_KEY = 26
} posting_columns_state;

enum {
    POSTING_COLUMNS_PICTURE_NONE = 0,
    POSTING_COLUMNS_PICTURE_THERE = 1,
    POSTING_COLUMNS_PICTURE_UNSHOWABLE = 2
};

enum {
    POSTING_COLUMNS_DEED_NONE = 0,
    POSTING_COLUMNS_DEED_NEW = 1,
    POSTING_COLUMNS_DEED_CHANGE = 2,
    POSTING_COLUMNS_DEED_BY_HAND = 3
};

enum {
    POSTING_COLUMNS_CHANNEL_ON = 1,
    POSTING_COLUMNS_CHANNEL_OFF = 2,
    POSTING_COLUMNS_CHANNEL_STOPPED = 3,
    POSTING_COLUMNS_CHANNEL_BY_HAND = 4,
    POSTING_COLUMNS_CHANNEL_DISABLED = 5
};

enum {
    POSTING_COLUMNS_UNREAD_GOES_TO = 1u,
    POSTING_COLUMNS_UNREAD_LEAVES = 2u,
    POSTING_COLUMNS_UNREAD_TITLE = 4u,
    POSTING_COLUMNS_UNREAD_DAY = 8u,
    POSTING_COLUMNS_UNREAD_STARTS = 16u,
    POSTING_COLUMNS_UNREAD_PRICES = 32u,
    POSTING_COLUMNS_UNREAD_BUTTON = 64u,
    POSTING_COLUMNS_UNREAD_TEXT = 128u,
    POSTING_COLUMNS_UNREAD_PICTURES = 256u,
    POSTING_COLUMNS_UNREAD_DEED = 512u,
    POSTING_COLUMNS_UNREAD_HASH = 1024u,
    POSTING_COLUMNS_UNREAD_SENTENCE = 2048u
};

typedef struct posting_columns_item {
    core_str_t title;
    core_str_t channel;
    core_str_t leaves_words;
    core_str_t needs;
    core_str_t step;
    core_str_t picture;
    core_str_t lang;
    int64_t leaves;
    int32_t night;
    uint8_t item_id[POSTING_COLUMNS_ID_BYTES];
    uint8_t post_id[POSTING_COLUMNS_ID_BYTES];
    uint8_t pub_id[POSTING_COLUMNS_ID_BYTES];
    uint8_t has_item_id;
    uint8_t has_post_id;
    uint8_t has_pub_id;
    uint8_t has_night;
    uint8_t state;
    uint8_t step_kind;
    uint8_t picture_state;
    uint8_t test;
    uint8_t can_approve;
    uint8_t reserved[3];
} posting_columns_item;

typedef struct posting_columns_waiting {
    posting_columns_item item;
    core_str_t beginning;
} posting_columns_waiting;

typedef struct posting_columns_show {
    posting_columns_item item;
    core_str_t goes_to;
    core_str_t prices;
    core_str_t button;
    core_str_t deed_words;
    core_str_t written;
    core_str_t text;
    core_str_t hash;
    core_str_t state_says;
    int64_t starts;
    int64_t ends;
    uint32_t revision;
    int32_t day;
    uint32_t unread;
    uint8_t event_id[POSTING_COLUMNS_ID_BYTES];
    uint8_t has_event_id;
    uint8_t has_day;
    uint8_t deed;
    uint8_t channel_state;
    uint8_t can_delete;
    uint8_t reserved[7];
} posting_columns_show;

typedef struct posting_columns_picture {
    core_str_t picture;
    core_str_t name;
    uint8_t item_id[POSTING_COLUMNS_ID_BYTES];
    uint8_t has_item_id;
    uint8_t reserved[7];
} posting_columns_picture;

typedef struct posting_columns_place {
    core_str_t channel;
    core_str_t address;
    core_str_t says;
    int64_t since;
    uint32_t version;
    uint8_t item_id[POSTING_COLUMNS_ID_BYTES];
    uint8_t has_item_id;
    uint8_t state;
    uint8_t reserved[2];
} posting_columns_place;

typedef struct posting_columns_note {
    core_str_t note_id;
    core_str_t text;
} posting_columns_note;

extern const face_states posting_columns_states;
extern const rows_table posting_columns_waiting_table;
extern const rows_table posting_columns_show_table;

__attribute__((warn_unused_result)) uint8_t posting_columns_state_of_group(uint8_t group);
__attribute__((warn_unused_result)) const char *posting_columns_state_word(uint8_t state);
__attribute__((warn_unused_result)) const char *posting_columns_state_short(uint8_t state);
__attribute__((warn_unused_result)) const char *posting_columns_state_long(uint8_t state);
__attribute__((warn_unused_result)) const char *posting_columns_state_waiting(uint8_t state);
__attribute__((warn_unused_result)) uint8_t posting_columns_state_tone(uint8_t state);
__attribute__((warn_unused_result)) const char *posting_columns_channel_state_word(uint8_t state);

__attribute__((warn_unused_result)) core_str_t posting_columns_channel_words(core_str_t name, uint8_t channel, char *place, size_t room);
__attribute__((warn_unused_result)) core_str_t posting_columns_beginning(core_str_t text, char *place, size_t room);

void posting_columns_put_waiting(rows *builder, const posting_columns_waiting *waiting);
void posting_columns_put_show(rows *builder, const posting_columns_show *show);
void posting_columns_put_picture(rows *builder, const posting_columns_picture *picture);
void posting_columns_put_place(rows *builder, const posting_columns_place *place);
void posting_columns_put_note(rows *builder, const posting_columns_note *note);
__attribute__((warn_unused_result)) bool posting_columns_before_yes(uint16_t shape, const char *name);
__attribute__((warn_unused_result)) bool posting_columns_names_amount(core_str_t text);

#endif
