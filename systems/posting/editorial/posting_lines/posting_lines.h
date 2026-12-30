#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_LINES_POSTING_LINES_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_LINES_POSTING_LINES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/str.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_route/posting_route.h"

typedef enum posting_part {
    POSTING_PART_NONE = 0,
    POSTING_PART_REASON = 1,
    POSTING_PART_ACTION = 2,
    POSTING_PART_DO = 3,
    POSTING_PART_PUB = 4,
    POSTING_PART_PROPOSED = 5,
    POSTING_PART_CHANNEL = 6,
    POSTING_PART_OTHER = 7,
    POSTING_PART_STATE = 8,
    POSTING_PART_HASH = 9,
    POSTING_PART_BUTTON = 10,
    POSTING_PART_PLACE = 11,
    POSTING_PART_AFTER = 12,
    POSTING_PART_WRITTEN = 13,
    POSTING_PART_ONLINE = 14,
    POSTING_PARTS = 15
} posting_part;

typedef struct posting_part_span {
    uint32_t start;
    uint32_t end;
} posting_part_span;

enum {
    POSTING_LINE_DONE_AT = 2 * EDITORIAL_ID_BYTES + 1,
    POSTING_LINE_REASON_AT = POSTING_LINE_DONE_AT + 2,
    POSTING_LINE_LEAST_BYTES = POSTING_LINE_REASON_AT + 1,
    POSTING_LINE_DAY_AT = POSTING_LINE_LEAST_BYTES + 1
};

enum {
    POSTING_STEP_UNDECIDED = 0,
    POSTING_STEP_FOR_YES = 1,
    POSTING_STEP_AGAINST_YES = 2
};

enum {
    POSTING_PARTS_FLAG_DO_UNMARKED = 1u,
    POSTING_PARTS_FLAG_UNKNOWN_ACTION = 2u,
    POSTING_PARTS_FLAG_SAID_APPROVE = 4u,
    POSTING_PARTS_FLAG_ONLINE_AGAINST = 8u,
    POSTING_PARTS_FLAG_ACTION_SEEN = 16u,
    POSTING_PARTS_FLAG_ACTION_MARKED = 32u,
    POSTING_PARTS_FLAG_ACTION_UNMARKED = 64u,
    POSTING_PARTS_FLAG_ACTION_AGAINST = 128u
};

typedef enum posting_action_verdict {
    POSTING_ACTION_NO = 0,
    POSTING_ACTION_YES = 1,
    POSTING_ACTION_ONLY_IF_SAID = 2,
    POSTING_ACTION_UNKNOWN = 3
} posting_action_verdict;

typedef struct posting_parts {
    posting_part_span spans[POSTING_PARTS];
    uint32_t twice;
    uint8_t open;
    uint8_t against_yes;
    uint8_t flags;
    uint8_t reserved;
} posting_parts;

typedef struct posting_lines_yes_ask {
    const posting_parts *parts;
    const char *list_action;
    uint8_t can_approve;
    uint8_t has_step;
    uint8_t has_needs;
    uint8_t reserved[5];
} posting_lines_yes_ask;

typedef struct posting_lines_yes_out {
    uint8_t can_approve;
    uint8_t set_unread;
    uint8_t fill_step_from_list;
    uint8_t fill_needs_from_online;
    uint8_t fill_needs_from_refused;
    uint8_t fill_needs_from_list;
    uint8_t reserved[2];
} posting_lines_yes_out;

_Static_assert(sizeof(posting_parts) == 128, "posting_parts is 128 bytes");

enum {
    POSTING_SHUT_DISABLED = 1,
    POSTING_SHUT_OFF = 2,
    POSTING_SHUT_NO_KEY = 4,
    POSTING_SHUT_STOPPED = 8
};

enum {
    POSTING_SENDS = POSTING_SHUT_DISABLED | POSTING_SHUT_OFF | POSTING_SHUT_NO_KEY,
    POSTING_SENDS_NAMES_DISABLED = POSTING_SHUT_OFF | POSTING_SHUT_NO_KEY,
    POSTING_SENDS_NAMES_OFF = POSTING_SHUT_DISABLED | POSTING_SHUT_NO_KEY,
    POSTING_SENDS_NAMES_KEY = POSTING_SHUT_DISABLED | POSTING_SHUT_OFF
};

typedef struct posting_view_buf {
    char *data;
    size_t cap;
    size_t used;
    bool overflow;
    uint8_t shut;
    uint8_t unread_more;
    uint8_t has_unread;
    bool is_unread_online;
    uint8_t pad;
    uint16_t whole;
    posting_parts *parts;
} posting_view_buf;

typedef enum posting_lines_look {
    POSTING_LINES_LOOK_STEP = 0,
    POSTING_LINES_LOOK_SENTENCE = 1
} posting_lines_look;

enum { POSTING_LINES_ENDING = 4, POSTING_LINES_MOVED_BYTES = 14 };

typedef struct posting_lines_place {
    uint8_t kind;
    uint8_t is_test;
    uint8_t ending_bytes;
    uint8_t reserved;
    char ending[POSTING_LINES_ENDING];
} posting_lines_place;

typedef struct posting_lines_moved {
    posting_lines_place now;
    posting_lines_place shown;
    bool has_new_words;
} posting_lines_moved;

typedef struct posting_lines_pictures {
    const uint8_t *event_id;
    core_str_t names;
    uint8_t channel;
    uint8_t reserved[7];
} posting_lines_pictures;

void posting_view_buf_put_shut(posting_view_buf *buf, uint8_t sends);
void posting_view_buf_put_closed(posting_view_buf *buf);
void posting_view_buf_put_again(posting_view_buf *buf);
__attribute__((warn_unused_result)) bool posting_view_buf_put_read_step(posting_view_buf *buf);
void posting_view_buf_keep_unread(posting_view_buf *buf, const uint8_t *post_id, uint8_t more, bool is_online);
void posting_view_buf_drop_unread(posting_view_buf *buf);
__attribute__((warn_unused_result)) const uint8_t *posting_view_buf_unread(const posting_view_buf *buf);
enum { POSTING_VIEW_DATE_DIGITS = 2, POSTING_VIEW_CLOCK_DIGITS = 2 };

enum {
    POSTING_LINES_PERIOD_ID_SIGNS = EDITORIAL_ID_BYTES * CORE_HEX_SIGNS_OF_BYTE,
    POSTING_LINES_PERIOD_VERDICT_AT = POSTING_LINES_PERIOD_ID_SIGNS + 1,
    POSTING_LINES_PERIOD_VERDICT_END,
    POSTING_LINES_PERIOD_REASON_AT,
    POSTING_LINES_PERIOD_APPROVED_BYTES
};

void posting_view_buf_raw(posting_view_buf *buf, const char *text, size_t len);
void posting_view_buf_cstr(posting_view_buf *buf, const char *text);
void posting_view_buf_end_cut(posting_view_buf *buf, core_str_t words);
void posting_view_buf_hex(posting_view_buf *buf, const uint8_t *bytes, size_t len);
void posting_view_buf_u64(posting_view_buf *buf, uint64_t value);
void posting_view_buf_i64(posting_view_buf *buf, int64_t value);
void posting_view_buf_plain(posting_view_buf *buf, const char *text, size_t len);
void posting_view_buf_digits(posting_view_buf *buf, uint64_t value, uint32_t width);
void posting_view_buf_length(posting_view_buf *buf, uint32_t seconds);
void posting_view_buf_day(posting_view_buf *buf, int32_t year, uint8_t month, uint8_t day);
void posting_view_buf_clock(posting_view_buf *buf, uint8_t hour, uint8_t minute);
void posting_view_buf_id(posting_view_buf *buf, const char *label, const uint8_t id_bytes[EDITORIAL_ID_BYTES]);
void posting_view_buf_part(posting_view_buf *buf, posting_part part, const char *label);
void posting_view_buf_part_end(posting_view_buf *buf);
__attribute__((warn_unused_result)) core_str_t posting_view_buf_part_of(const posting_view_buf *buf, posting_part part);
void posting_view_buf_part_cstr(posting_view_buf *buf, posting_part part, const char *label, const char *text);
void posting_view_buf_part_id(posting_view_buf *buf, posting_part part, const char *label,
                              const uint8_t id_bytes[EDITORIAL_ID_BYTES]);
void posting_view_buf_mark_step(posting_view_buf *buf, const char *action);
void posting_view_buf_mark_action(posting_view_buf *buf, const char *action);
void posting_view_buf_mark_online(posting_view_buf *buf, const char *action);
void posting_view_buf_mark_said_approve(posting_view_buf *buf);
__attribute__((warn_unused_result)) const char *posting_lines_action_named(core_str_t action);
__attribute__((warn_unused_result)) posting_action_verdict posting_lines_action_verdict(core_str_t action);
__attribute__((warn_unused_result)) posting_action_verdict posting_lines_action_verdict_cstr(const char *action);
__attribute__((warn_unused_result)) size_t posting_lines_action_count(void);
__attribute__((warn_unused_result)) const char *posting_lines_action_at(size_t index);
__attribute__((warn_unused_result)) posting_lines_yes_out posting_lines_decide_yes(const posting_lines_yes_ask *ask);

__attribute__((warn_unused_result)) bool posting_view_narrow_u32(size_t value, uint32_t *out);
__attribute__((warn_unused_result)) bool posting_view_narrow_u8(uint32_t value, uint8_t *out);
void posting_view_put_past_end(posting_view_buf *buf, size_t offset, size_t total);
void posting_view_put_more(posting_view_buf *buf, size_t left, size_t next_offset);
__attribute__((warn_unused_result)) int64_t posting_view_utc(int64_t time_us);
void posting_view_put_look_first(posting_view_buf *buf, core_str_t number, posting_lines_look how);

__attribute__((warn_unused_result)) posting_lines_place posting_lines_place_of(const posting_route_ids *ids, uint8_t kind, uint8_t is_test);
void posting_lines_put_place(posting_view_buf *buf, const posting_lines_place *place);
void posting_lines_put_moved(posting_view_buf *buf, const posting_lines_moved *moved, core_str_t channel_name);
__attribute__((warn_unused_result)) size_t posting_lines_pack_moved(const posting_lines_moved *moved, char dst[POSTING_LINES_MOVED_BYTES]);
__attribute__((warn_unused_result)) bool posting_lines_read_moved(core_str_t text, posting_lines_moved *moved);

__attribute__((warn_unused_result)) const posting_content_event *posting_lines_event(const posting_content_state *content,
                                               const uint8_t event_id[EDITORIAL_ID_BYTES]);
void posting_lines_append_images(posting_view_buf *buf, const posting_content_state *content,
                                 const posting_lines_pictures *pictures);

__attribute__((warn_unused_result)) bool posting_lines_text_is_kept(uint8_t post_state);
void posting_view_put_no_step(posting_view_buf *buf, const char *label, const char *note, const char *end);
void posting_lines_put_text(posting_view_buf *buf, const char *label, core_str_t value);
void posting_lines_put_wait_head(posting_view_buf *buf, uint32_t revision, uint8_t channel, const char *state);
void posting_lines_put_wait_ids(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_lines_put_todo(posting_view_buf *buf, core_str_t typed_number, const char *todo, uint8_t sends);
void posting_lines_put_missing(posting_view_buf *buf, uint32_t count, const uint8_t post_id[EDITORIAL_ID_BYTES],
                               bool is_approve);
void posting_lines_put_leaving_step(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES], bool asks_nothing);
__attribute__((warn_unused_result)) const char *posting_lines_gone_todo(bool is_lost, bool spares_new);
__attribute__((warn_unused_result)) const char *posting_lines_too_late_todo(void);
void posting_lines_put_too_late(posting_view_buf *buf);
void posting_lines_put_row_end(posting_view_buf *buf);

__attribute__((warn_unused_result)) uint64_t posting_lines_stream_from_hash(const uint8_t hash[IO_HASH_BYTES]);
void posting_lines_put_blob_ref(posting_view_buf *buf, const char *label, const uint8_t hash[IO_HASH_BYTES],
                                uint32_t bytes);
__attribute__((warn_unused_result)) bool posting_lines_has_looks(const posting_content_channel *channel);
__attribute__((warn_unused_result)) bool posting_lines_is_moved_line(ev_bytes tail, size_t start, size_t len);
__attribute__((warn_unused_result)) uint64_t posting_lines_messages_age_s(int64_t now_us, uint32_t waiting_count, int64_t oldest_received_utc);
void posting_lines_put_messages(posting_view_buf *buf, int64_t now_us, uint32_t waiting_count,
                                int64_t oldest_received_utc);
void posting_lines_put_address(posting_view_buf *buf, core_str_t url);
__attribute__((warn_unused_result)) size_t posting_lines_image_name_bytes(uint32_t image_count);

#endif
