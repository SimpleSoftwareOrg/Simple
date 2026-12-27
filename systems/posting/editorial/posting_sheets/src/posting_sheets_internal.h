#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_SRC_POSTING_SHEETS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_SRC_POSTING_SHEETS_INTERNAL_H

#include "systems/posting/editorial/posting_sheets/posting_sheets.h"

enum { POSTING_SHEETS_KEY_HEADING = 20, POSTING_SHEETS_KEY_WAY = 21, POSTING_SHEETS_KEY_WHERE = 22, POSTING_SHEETS_KEY_TITLE_SHORT = 23 };

enum { POSTING_SHEETS_HELD_BYTES = 160 };

enum { POSTING_SHEETS_LINE_KEY_ID = 1, POSTING_SHEETS_LINE_KEY_TEXT = 2 };

typedef struct posting_sheets_source {
    const posting_sheets_viewer *viewer;
    const posting_content_state *content;
    const uint8_t *event_id;
    core_str_t text;
    int64_t start_utc;
    int32_t base_offset_s;
    uint8_t post_state;
    uint8_t channel;
    uint8_t dropped_warnings;
    uint8_t reserved;
} posting_sheets_source;

enum {
    POSTING_SHEETS_WAITING_KEY_ID = 1,
    POSTING_SHEETS_WAITING_KEY_OPEN = 2,
    POSTING_SHEETS_WAITING_KEY_TITLE = 3,
    POSTING_SHEETS_WAITING_KEY_NIGHT = 4,
    POSTING_SHEETS_WAITING_KEY_CHANNEL = 5,
    POSTING_SHEETS_WAITING_KEY_STATE = 6,
    POSTING_SHEETS_WAITING_KEY_STATE_WORDS = 7,
    POSTING_SHEETS_WAITING_KEY_LEAVES = 8,
    POSTING_SHEETS_WAITING_KEY_NEEDS = 9,
    POSTING_SHEETS_WAITING_KEY_BEGINNING = 10,
    POSTING_SHEETS_WAITING_KEY_TEST = 11
};

enum {
    POSTING_SHEETS_POST_KEY_ID = 1,
    POSTING_SHEETS_POST_KEY_TITLE = 2,
    POSTING_SHEETS_POST_KEY_CHANNEL = 3,
    POSTING_SHEETS_POST_KEY_STATE = 4,
    POSTING_SHEETS_POST_KEY_STATE_WORDS = 5,
    POSTING_SHEETS_POST_KEY_STATE_SAYS = 6,
    POSTING_SHEETS_POST_KEY_LEAVES = 7,
    POSTING_SHEETS_POST_KEY_LEAVES_WORDS = 8,
    POSTING_SHEETS_POST_KEY_NEEDS = 9,
    POSTING_SHEETS_POST_KEY_STEP = 10,
    POSTING_SHEETS_POST_KEY_TEXT = 11,
    POSTING_SHEETS_POST_KEY_DAY = 12,
    POSTING_SHEETS_POST_KEY_STARTS = 13,
    POSTING_SHEETS_POST_KEY_ENDS = 14,
    POSTING_SHEETS_POST_KEY_PRICES = 15,
    POSTING_SHEETS_POST_KEY_BUTTON = 16,
    POSTING_SHEETS_POST_KEY_TEST = 17
};

enum {
    POSTING_SHEETS_PICTURE_KEY_ID = 1,
    POSTING_SHEETS_PICTURE_KEY_NAME = 2
};

enum {
    POSTING_SHEETS_PLACE_KEY_ID = 1,
    POSTING_SHEETS_PLACE_KEY_CHANNEL = 2,
    POSTING_SHEETS_PLACE_KEY_STATE = 3,
    POSTING_SHEETS_PLACE_KEY_STATE_WORDS = 4,
    POSTING_SHEETS_PLACE_KEY_SINCE = 5,
    POSTING_SHEETS_PLACE_KEY_SAYS = 6
};

enum {
    POSTING_SHEETS_NOTE_KEY_ID = 1,
    POSTING_SHEETS_NOTE_KEY_TEXT = 2
};

enum {
    POSTING_SHEETS_UNREAD_KEY_ID = 1,
    POSTING_SHEETS_UNREAD_KEY_TEXT = 2
};

enum {
    POSTING_SHEETS_PLANNED_KEY_ID = 1,
    POSTING_SHEETS_PLANNED_KEY_OPEN = 2,
    POSTING_SHEETS_PLANNED_KEY_TITLE = 3,
    POSTING_SHEETS_PLANNED_KEY_NIGHT = 4,
    POSTING_SHEETS_PLANNED_KEY_CHANNEL = 5,
    POSTING_SHEETS_PLANNED_KEY_LEAVES = 6,
    POSTING_SHEETS_PLANNED_KEY_TEST = 7,
    POSTING_SHEETS_PLANNED_KEY_BEGINNING = 8
};

enum {
    POSTING_SHEETS_NOT_SENT_KEY_ID = 1,
    POSTING_SHEETS_NOT_SENT_KEY_OPEN = 2,
    POSTING_SHEETS_NOT_SENT_KEY_TITLE = 3,
    POSTING_SHEETS_NOT_SENT_KEY_NIGHT = 4,
    POSTING_SHEETS_NOT_SENT_KEY_CHANNEL = 5,
    POSTING_SHEETS_NOT_SENT_KEY_STATE = 6,
    POSTING_SHEETS_NOT_SENT_KEY_STATE_WORDS = 7,
    POSTING_SHEETS_NOT_SENT_KEY_LEAVES = 8,
    POSTING_SHEETS_NOT_SENT_KEY_NEEDS = 9,
    POSTING_SHEETS_NOT_SENT_KEY_STEP = 10,
    POSTING_SHEETS_NOT_SENT_KEY_TEST = 11,
    POSTING_SHEETS_NOT_SENT_KEY_BEGINNING = 12
};

enum {
    POSTING_SHEETS_FACT_KEY_ID = 1,
    POSTING_SHEETS_FACT_KEY_LABEL = 2,
    POSTING_SHEETS_FACT_KEY_WORDS = 3
};

enum {
    POSTING_SHEETS_TIME_KEY_ID = 1,
    POSTING_SHEETS_TIME_KEY_LABEL = 2,
    POSTING_SHEETS_TIME_KEY_AT = 3
};

core_str_t posting_sheets_told(core_str_t text, uint8_t state);
core_str_t posting_sheets_says(core_str_t text, uint8_t state);
core_str_t posting_sheets_or_ask(core_str_t told, const posting_columns_item *item);
bool posting_sheets_is_said_above(const posting_columns_note *note, const posting_columns_show *post, bool has_date);
void posting_sheets_put_sentence(rows *builder, uint8_t key, core_str_t text);
void posting_sheets_hide_row(posting_columns_item *item, const posting_sheets_viewer *viewer);
void posting_sheets_hide_post(posting_page_show_work *work, const posting_page_fill_plan *plan, const posting_sheets_viewer *viewer);
void posting_sheets_call(posting_view_buf *buf, const posting_columns_item *item, const posting_sheets_source *source);
bool posting_sheets_has_a_name(const posting_sheets_source *source);
void posting_sheets_gather(const posting_page_wait_source *source, uint32_t index, posting_sheets_source *said, posting_columns_waiting *row);
posting_sheets_source posting_sheets_source_of(const posting_page_wait_row *row, const posting_sheets_viewer *viewer);
core_str_t posting_sheets_title(const posting_sheets_source *source, core_str_t name, char room[POSTING_SHEETS_TITLE_BYTES]);
void posting_sheets_say_row(rows *builder, uint16_t shape, const posting_columns_waiting *row, const posting_sheets_source *source);
void posting_sheets_put_step(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_where(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_signs(rows *builder, core_str_t text);
void posting_sheets_put_waiting(rows *builder, const posting_columns_waiting *waiting);
void posting_sheets_put_planned(rows *builder, const posting_columns_waiting *planned);
void posting_sheets_put_not_sent(rows *builder, const posting_columns_waiting *not_sent);
void posting_sheets_put_facts(rows *builder, const posting_columns_show *post, const posting_sheets_source *source);
uint8_t posting_sheets_lacks_to_approve(const posting_sheets_viewer *viewer);
uint8_t posting_sheets_lacks_to_send_again(const posting_sheets_viewer *viewer);
uint8_t posting_sheets_lacks_for_step(const posting_sheets_viewer *viewer, core_str_t step);
core_str_t posting_sheets_without_refused_steps(const posting_sheets_viewer *viewer, core_str_t text);
void posting_sheets_put_lacking(posting_view_buf *buf, const char *why, uint8_t lacks);
void posting_sheets_put_no_yes(posting_view_buf *buf);
bool posting_sheets_note_state(posting_columns_item *item, const posting_sheets_source *source);
uint16_t posting_sheets_state_shape(uint8_t state);
void posting_sheets_put_state_row(rows *builder, uint8_t state);
void posting_sheets_put_channel_line(rows *builder, core_str_t channel, bool show);
void posting_sheets_note_place(posting_columns_place *place, const posting_content_state *content);
uint8_t posting_sheets_state_left(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_sheets_viewer *viewer);
typedef enum posting_sheets_doubt {
    POSTING_SHEETS_DOUBT_POST = 0,
    POSTING_SHEETS_DOUBT_CHANGE = 1,
    POSTING_SHEETS_DOUBT_DELETION = 2,
    POSTING_SHEETS_DOUBT_OLDER = 3
} posting_sheets_doubt;

const char *posting_sheets_says_left(const posting_columns_item *item, const posting_sheets_source *source);
posting_sheets_doubt posting_sheets_doubt_of(const posting_columns_item *item, const posting_sheets_source *source);
bool posting_sheets_old_is_online(const posting_columns_item *item, const posting_content_state *content);
uint32_t posting_sheets_put_left(rows *builder, const posting_sheets_viewer *viewer, bool show_channel);
bool posting_sheets_note_channel(core_str_t name, char room[POSTING_COLUMNS_CHANNEL_BYTES], size_t *len);
bool posting_sheets_left_channel(const posting_sheets_viewer *viewer, char room[POSTING_COLUMNS_CHANNEL_BYTES], size_t *len);
bool posting_sheets_is_left(const posting_columns_item *item, const posting_sheets_viewer *viewer);
bool posting_sheets_is_change(const posting_columns_item *item, const posting_sheets_source *source);
goes_out_say posting_sheets_promise(const posting_columns_item *item, const posting_sheets_source *source);
goes_out_why posting_sheets_way_out(const posting_columns_item *item, const posting_sheets_source *source);
core_str_t posting_sheets_held_words(const posting_columns_item *item, const posting_sheets_source *source, char room[POSTING_SHEETS_HELD_BYTES]);
const char *posting_sheets_held_label(const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_place_fact(rows *builder, const posting_columns_place *place, core_str_t said_above, uint32_t index);
bool posting_sheets_put_date(rows *builder, const posting_columns_show *post, int64_t start_utc);
void posting_sheets_put_note(rows *builder, const posting_columns_note *note);
void posting_sheets_put_post(rows *builder, const posting_columns_show *post);
bool posting_sheets_comes_first(const posting_columns_note *note);
void posting_sheets_put_first(rows *builder, const posting_columns_note *note);
void posting_sheets_put_unread(rows *builder, uint32_t unread);

#endif
