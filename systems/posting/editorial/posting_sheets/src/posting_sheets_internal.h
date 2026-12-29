#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_SRC_POSTING_SHEETS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_SRC_POSTING_SHEETS_INTERNAL_H

#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/shown_state/shown_state.h"

enum { POSTING_SHEETS_HELD_BYTES = 160 };

enum {
    POSTING_SHEETS_STEP_APPROVE = 3,
    POSTING_SHEETS_STEP_LOOK = 4,
    POSTING_SHEETS_STEP_GONE = 5,
    POSTING_SHEETS_STEP_LOOK_NEW = 6,
    POSTING_SHEETS_STEPS = 7
};

typedef struct posting_sheets_said_keys {
    uint8_t text;
    uint8_t unsaid;
} posting_sheets_said_keys;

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
    uint8_t is_reason_added;
} posting_sheets_source;

typedef struct posting_sheets_line {
    const posting_columns_waiting *row;
    const posting_sheets_source *source;
    bool many_channels;
    bool wants_looks;
    uint8_t reserved[6];
} posting_sheets_line;

__attribute__((warn_unused_result)) core_str_t posting_sheets_told(core_str_t text, uint8_t state);
__attribute__((warn_unused_result)) core_str_t posting_sheets_says(core_str_t text, uint8_t state);
__attribute__((warn_unused_result)) core_str_t posting_sheets_or_ask(core_str_t told, const posting_columns_item *item);
__attribute__((warn_unused_result)) bool posting_sheets_is_said_above(const posting_columns_note *note, const posting_columns_show *post, bool has_date);
void posting_sheets_put_sentence(rows *builder, uint8_t key, core_str_t text);
void posting_sheets_hide_row(posting_columns_item *item, const posting_sheets_viewer *viewer);
void posting_sheets_hide_post(posting_page_show_work *work, const posting_page_fill_plan *plan, const posting_sheets_viewer *viewer);
void posting_sheets_call(posting_view_buf *buf, const posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) bool posting_sheets_has_a_name(const posting_sheets_source *source);
void posting_sheets_gather(const posting_page_wait_source *source, uint32_t index, posting_sheets_source *said, posting_columns_waiting *row);
__attribute__((warn_unused_result)) posting_sheets_source posting_sheets_source_of(const posting_page_wait_row *row, const posting_sheets_viewer *viewer);
__attribute__((warn_unused_result)) core_str_t posting_sheets_title(const posting_sheets_source *source, core_str_t name,
                                                                    char room[POSTING_SHEETS_TITLE_BYTES]);
void posting_sheets_say_row(rows *builder, uint16_t shape, const posting_columns_waiting *row, const posting_sheets_source *source);
void posting_sheets_put_step(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_where(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_signs(rows *builder, core_str_t text);
void posting_sheets_put_waiting(rows *builder, const posting_columns_waiting *waiting);
void posting_sheets_put_planned(rows *builder, const posting_columns_waiting *planned);
void posting_sheets_put_not_sent(rows *builder, const posting_columns_waiting *not_sent);
void posting_sheets_put_facts(rows *builder, const posting_columns_show *post, const posting_sheets_source *source);
__attribute__((warn_unused_result)) uint8_t posting_sheets_lacks_to_approve(const posting_sheets_viewer *viewer);
__attribute__((warn_unused_result)) uint8_t posting_sheets_lacks_to_send_again(const posting_sheets_viewer *viewer);
__attribute__((warn_unused_result)) uint8_t posting_sheets_lacks_for_step(const posting_sheets_viewer *viewer, core_str_t step);
__attribute__((warn_unused_result)) core_str_t posting_sheets_without_refused_steps(const posting_sheets_viewer *viewer, core_str_t text);
void posting_sheets_put_lacking(posting_view_buf *buf, const char *why, uint8_t lacks);
void posting_sheets_put_no_yes(posting_view_buf *buf);
__attribute__((warn_unused_result)) uint16_t posting_sheets_state_shape(uint8_t state);
void posting_sheets_put_state_row(rows *builder, uint8_t state);
void posting_sheets_put_channel_line(rows *builder, core_str_t channel, bool show);

__attribute__((warn_unused_result)) shown_state_facts posting_sheets_facts_of(const posting_sheets_source *source);
__attribute__((warn_unused_result)) bool posting_sheets_note_state(posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) const char *posting_sheets_says_left(const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_gather_left(const posting_page_wait_source *source, uint32_t slot, posting_sheets_source *said, posting_columns_waiting *row);
__attribute__((warn_unused_result)) goes_out_say posting_sheets_promise(const posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) core_str_t posting_sheets_held_words(const posting_columns_item *item, const posting_sheets_source *source,
                                                                         char room[POSTING_SHEETS_HELD_BYTES]);
__attribute__((warn_unused_result)) const char *posting_sheets_held_label(const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_place_fact(rows *builder, const posting_columns_place *place, core_str_t said_above, uint32_t index);
__attribute__((warn_unused_result)) bool posting_sheets_put_date(rows *builder, const posting_columns_show *post, int64_t start_utc);
void posting_sheets_put_note(rows *builder, const posting_columns_note *note);
void posting_sheets_put_post(rows *builder, const posting_columns_show *post);
__attribute__((warn_unused_result)) bool posting_sheets_comes_first(const posting_columns_note *note);
void posting_sheets_put_first(rows *builder, const posting_columns_note *note);
void posting_sheets_put_unread(rows *builder, uint32_t unread);
void posting_sheets_put_look(rows *builder, const posting_columns_show *post, const posting_content_state *content,
                             text_look_out *look_room);

__attribute__((warn_unused_result)) core_str_t posting_sheets_name(const posting_sheets_source *source, core_str_t name, char room[POSTING_SHEETS_TITLE_BYTES]);
__attribute__((warn_unused_result)) const char *posting_sheets_event_word(const posting_sheets_source *source);
__attribute__((warn_unused_result)) size_t posting_sheets_step_of(const posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) uint8_t posting_sheets_lacks_of(size_t way, const posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) bool posting_sheets_has_a_step(const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_next_step(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) const char *posting_sheets_unsaid(core_str_t text, uint8_t state);
__attribute__((warn_unused_result)) core_str_t posting_sheets_more_than_a_word(core_str_t text);
__attribute__((warn_unused_result)) bool posting_sheets_same_said(core_str_t one, core_str_t other, uint8_t state);
void posting_sheets_put_said(rows *builder, posting_sheets_said_keys keys, core_str_t text, uint8_t state);
__attribute__((warn_unused_result)) const char *posting_sheets_refused(void);
void posting_sheets_put_way_out(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_call(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_service(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
__attribute__((warn_unused_result)) const char *posting_sheets_left_there(const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_number(rows *builder, uint8_t key, const uint8_t item_id[POSTING_COLUMNS_ID_BYTES]);
void posting_sheets_put_words(rows *builder, uint8_t key, core_str_t text);
void posting_sheets_put_what(rows *builder, uint16_t shape, core_str_t number, const char *what);
void posting_sheets_put_row(rows *builder, const posting_sheets_line *line);
void posting_sheets_put_looks(rows *builder, const posting_columns_item *item, const posting_sheets_source *source);
void posting_sheets_put_when(rows *builder, const posting_columns_show *post, const posting_sheets_source *source);
void posting_sheets_put_prices(rows *builder, const posting_page_show_source *source);
void posting_sheets_put_finds(rows *builder, const posting_columns_show *post, const posting_content_state *content, text_look_out *look_room);
__attribute__((warn_unused_result)) bool posting_sheets_has_strange_signs(core_str_t text);
__attribute__((warn_unused_result)) bool posting_sheets_is_to_ask(core_str_t told, const posting_columns_item *item);
void posting_sheets_put_not_read(rows *builder, uint32_t unread, core_str_t text);

#endif
