#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_POSTING_PAGE_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_POSTING_PAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_page_said/posting_page_said.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum {
    POSTING_PAGE_ROW_TEXT_BYTES = 2048,
    POSTING_PAGE_MOMENT_BYTES = 64,
    POSTING_PAGE_LANG_BYTES = 2,
    POSTING_PAGE_REST_BYTES = 23,
    POSTING_PAGE_PICTURES_MAX = 4,
    POSTING_PAGE_PLACES_MAX = 16,
    POSTING_PAGE_TICKETS_MAX = 16,
    POSTING_PAGE_TICKET_BYTES = 200,
    POSTING_PAGE_PRICES_MAX = POSTING_PAGE_TICKETS_MAX * (POSTING_PAGE_TICKET_BYTES + 2),
    POSTING_PAGE_NOTES_MAX = 40,
    POSTING_PAGE_NOTE_ID_BYTES = 32,
    POSTING_PAGE_PLACE_SAYS_BYTES = 512,
    POSTING_PAGE_SHAPE_LINE = 1,
    POSTING_PAGE_KEY_TEXT = 1,
    POSTING_PAGE_WORD_STORED = 0,
    POSTING_PAGE_WORD_WITHDRAWN = 1,
    POSTING_PAGE_WORD_GONE_CHANNEL = 2,
    POSTING_PAGE_WORD_GONE_SERVICE = 3,
    POSTING_PAGE_WORD_TYPED_UNSEEN = 4,
    POSTING_PAGE_WORD_OLD_CHANGE = 5,
    POSTING_PAGE_DROPPED_DOUBT = 1,
    POSTING_PAGE_DROPPED_ONLINE = 2,
    POSTING_PAGE_ROW_LEFT = 3,
    POSTING_PAGE_LEFT_FIRST = 5,
    POSTING_PAGE_DEDUP_SLOTS = 8192,
    POSTING_PAGE_DEDUP_BYTES = 32768
};

_Static_assert(POSTING_PAGE_PRICES_MAX == 3232, "prices buffer holds 16 full tickets");
_Static_assert(POSTING_PAGE_TICKET_BYTES >= 128 + 1 + 33 + 8, "longest calendar ticket fits");
_Static_assert(POSTING_PAGE_PRICES_MAX <= 8192, "prices fit a page whole-text column");

typedef struct posting_page_wait_row {
    const posting_content_state *content;
    const approval_words_post *refuse_post;
    posting_content_approval *refuse_found;
    const uint8_t *event_id;
    core_str_t title;
    core_str_t channel_name;
    core_str_t text;
    core_str_t image_names;
    posting_when_plan plan;
    posting_when_moment due_moment;
    int64_t event_start_utc;
    int32_t base_offset_s;
    uint32_t image_count;
    uint8_t item_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t has_post_id;
    uint8_t has_pub_id;
    uint8_t channel;
    uint8_t group;
    uint8_t can_approve;
    uint8_t step_is_general;
    uint8_t post_state;
    uint8_t wait_reason;
    uint8_t dropped_warnings;
    uint8_t reserved[7];
} posting_page_wait_row;

typedef struct posting_page_room {
    char *row_text;
    char *channel;
    char *beginning;
    char *moment;
    char *lang;
    posting_route_address *picture;
    posting_parts *parts;
    size_t row_text_cap;
    size_t channel_cap;
    size_t beginning_cap;
    size_t moment_cap;
} posting_page_room;

typedef void (*posting_page_gather_fn)(const void *ctx, const posting_order_key *item,
                                       posting_page_wait_row *row, posting_view_buf *text_buf);
typedef uint8_t (*posting_page_channel_fn)(const void *ctx, const posting_order_key *item);

typedef struct posting_page_wait_source {
    const void *ctx;
    const posting_order_key *chosen;
    posting_page_room *room;
    posting_page_gather_fn gather;
    posting_page_channel_fn channel_of;
    uint32_t chosen_count;
    uint32_t reserved;
    size_t offset;
    size_t total;
} posting_page_wait_source;

typedef struct posting_page_ticket {
    core_str_t name_en;
    core_str_t name_bg;
    int64_t price;
    uint8_t per_couple;
    uint8_t reserved[7];
} posting_page_ticket;

typedef struct posting_page_show_place {
    core_str_t channel_name;
    core_str_t address;
    int64_t since;
    uint32_t version;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t channel;
    uint8_t group;
    uint8_t pub_state;
    uint8_t word_kind;
    uint8_t wait_reason;
} posting_page_show_place;

typedef struct posting_page_show_input {
    posting_page_wait_row base;
    const posting_page_ticket *tickets;
    const posting_page_show_place *places;
    const char *list_action;
    const char *list_todo;
    uint32_t revision;
    uint32_t ticket_count;
    uint32_t place_count;
    uint32_t place_total;
    uint32_t raw_image_count;
    int32_t day;
    uint8_t post_state;
    uint8_t pub_state;
    uint8_t deed_kind;
    uint8_t pub_stopped;
    uint8_t pub_disabled;
    uint8_t switched_off;
    uint8_t has_event;
    uint8_t has_day;
    uint8_t pub_word_kind;
    uint8_t reserved[6];
    int64_t event_end_utc;
} posting_page_show_input;

typedef void (*posting_page_place_fn)(const void *ctx, uint32_t index, posting_page_show_place *place);
typedef void (*posting_page_ticket_fn)(const void *ctx, uint32_t index, posting_page_ticket *ticket);

typedef struct posting_page_show_work {
    posting_columns_show show;
    posting_columns_note notes[POSTING_PAGE_NOTES_MAX];
    char note_ids[POSTING_PAGE_NOTES_MAX][POSTING_PAGE_NOTE_ID_BYTES];
    char place_says[POSTING_PAGE_PLACES_MAX][POSTING_PAGE_PLACE_SAYS_BYTES];
    posting_columns_picture pics[POSTING_PAGE_PICTURES_MAX];
    posting_columns_place places[POSTING_PAGE_PLACES_MAX];
    posting_page_said_pub_span pub_spans[POSTING_PAGE_PLACES_MAX];
    posting_route_address pic_temp;
    uint8_t place_says_ok[POSTING_PAGE_PLACES_MAX];
} posting_page_show_work;

typedef struct posting_page_show_room {
    posting_page_room wait;
    const void *place_ctx;
    posting_page_place_fn get_place;
    posting_page_ticket_fn get_ticket;
    char *prices;
    char *ticket;
    char *pic_addr;
    char *place_chan;
    posting_page_show_work *work;
    size_t prices_cap;
    size_t ticket_cap;
    size_t pic_addr_cap;
    size_t place_chan_cap;
    uint32_t picture_count;
    uint32_t place_count;
    uint32_t place_total;
    uint32_t reserved;
} posting_page_show_room;

void posting_page_build_wait(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                             posting_page_room *room, posting_columns_waiting *dest);
void posting_page_gather_and_build(const posting_page_wait_source *src, uint32_t index,
                                   posting_view_buf *text_buf, posting_columns_waiting *dest);
void posting_page_fill_wait(rows *builder, const void *subject);

uint8_t posting_page_state_of_pub(uint8_t pub_state, uint8_t wait_reason);
uint8_t posting_page_state_of_group(uint8_t group, uint8_t wait_reason);
uint8_t posting_page_state_of_post(uint8_t post_state, size_t text_len);
void posting_page_build_show(const posting_page_show_input *input, const posting_view_buf *sheet,
                             posting_page_show_room *room, posting_columns_show *dest);
void posting_page_fill_show(rows *builder, const void *subject);

typedef struct posting_page_show_source {
    const posting_page_show_input *input;
    const posting_view_buf *sheet;
    posting_page_show_room *room;
} posting_page_show_source;

typedef struct posting_page_fill_plan {
    uint32_t pic_count;
    uint32_t notes_fit;
    uint32_t pics_fit;
    uint32_t places_fit;
    uint32_t note_count;
    uint32_t used;
    uint8_t note_overflow;
    uint8_t reserved[7];
} posting_page_fill_plan;

void posting_page_plan_show(const posting_page_show_source *src, posting_page_fill_plan *plan);

void posting_page_fill_text_line(rows *builder, const void *subject);
void posting_page_put_held_back(posting_view_buf *buf, const approval_words_post *post);
bool posting_page_old_post_stays(const approval_words_post *post);
void posting_page_put_taken_down(posting_view_buf *buf, const approval_words_post *post);
bool posting_page_say_changed_setup(posting_view_buf *buf, const posting_content_state *content,
                                    const unsigned char *line, size_t len);
void posting_page_put_answer_words(posting_view_buf *buf, ev_bytes tail);

typedef struct posting_page_dedup_row {
    const uint8_t *post_id;
    const uint8_t *pub_id;
    int64_t changed_us;
    uint32_t revision;
    uint32_t slot;
    uint8_t is_pub;
    uint8_t group;
    uint8_t pub_state;
    uint8_t wait_reason;
    uint8_t is_paused;
    uint8_t reserved[7];
} posting_page_dedup_row;

typedef bool (*posting_page_dedup_read_fn)(const void *ctx, uint8_t is_pub, uint32_t slot, posting_page_dedup_row *row);
typedef void (*posting_page_dedup_hide_fn)(const void *ctx, uint8_t is_pub, uint32_t slot);
typedef bool (*posting_page_dedup_skip_fn)(const void *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES]);
typedef bool (*posting_page_next_fn)(const void *ctx, posting_order_key *cursor);

typedef struct posting_page_dedup_ops {
    posting_page_dedup_read_fn read_row;
    posting_page_dedup_hide_fn hide_row;
    uint32_t post_cap;
    uint32_t pub_cap;
} posting_page_dedup_ops;

typedef struct posting_page_dedup_table {
    unsigned char *buf;
    const void *ctx;
    const posting_page_dedup_ops *ops;
    const int64_t *post_rank;
    const int64_t *pub_rank;
} posting_page_dedup_table;

typedef struct posting_page_cursor {
    const void *ctx;
    posting_page_next_fn next;
} posting_page_cursor;

void posting_page_dedup_list(const posting_page_dedup_table *table, posting_page_dedup_skip_fn skip_post, const void *skip_ctx);
uint8_t posting_page_dedup_flags(const posting_page_dedup_table *table, const uint8_t post_id[EDITORIAL_ID_BYTES]);
uint32_t posting_page_skip_items(const posting_page_cursor *scan, const uint8_t *after, posting_order_key *cursor);
uint32_t posting_page_take_items(const posting_page_cursor *scan, posting_order_key *cursor, uint32_t rows_wanted, posting_order_key *chosen);

#endif
