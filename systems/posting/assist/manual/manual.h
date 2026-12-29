#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_MANUAL_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_MANUAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/post/post.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    MANUAL_OPEN_CAP = 64,
    MANUAL_PENDING_CAP = 64,
    MANUAL_HISTORY_CAP = 4096,
    MANUAL_IMAGE_BASE_MAX = 256,
    MANUAL_EMIT_MAX = 3,
    MANUAL_EMIT_PAYLOAD_MAX = EDITORIAL_PUB_LIVE_BYTES + EDITORIAL_LIVE_TAIL_MAX,
    MANUAL_PUB_KEY_INPUT_BYTES = ASSIST_ID_BYTES + 4 + 1,
    MANUAL_OPEN_PACK_BYTES = 96,
    MANUAL_HISTORY_RECORD_BYTES = 552,
    MANUAL_STATE_BYTES = 2270568
};

enum {
    MANUAL_PACK_EMPTY = 0,
    MANUAL_PACK_OPEN = 1,
    MANUAL_PACK_LINKED = 2,
    MANUAL_PACK_CLOSED = 3
};

enum {
    MANUAL_OUTCOME_NONE = 0,
    MANUAL_OUTCOME_ACCEPTED = 1,
    MANUAL_OUTCOME_REJECTED = 2,
    MANUAL_OUTCOME_IGNORED = 3,
    MANUAL_OUTCOME_DUPLICATE = 4
};

enum {
    MANUAL_CHECK_TEXT_PASTED = 1,
    MANUAL_CHECK_IMAGES_IN_ORDER = 2,
    MANUAL_CHECK_DATE_TIME_SET = 3,
    MANUAL_CHECK_LINK_CHECKED = 4,
    MANUAL_CHECK_MAX = 4
};

typedef struct manual_open_pack {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint64_t opened_seq;
    uint32_t revision;
    uint16_t attempt;
    uint8_t state;
    uint8_t channel;
    uint8_t alerted;
    uint8_t reserved[7];
    uint8_t approval_hash[ASSIST_HASH_BYTES];
} manual_open_pack;

typedef struct manual_history_record {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t closed_utc;
    uint32_t person;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t state;
    uint8_t close_reason;
    uint8_t alerted;
    uint8_t reserved[6];
    char url[ASSIST_URL_MAX];
} manual_history_record;

typedef struct manual_state {
    manual_open_pack open_packs[MANUAL_OPEN_CAP];
    manual_history_record history[MANUAL_HISTORY_CAP];
    uint64_t open_order;
    uint32_t open_count;
    uint32_t history_count;
    uint32_t history_head;
    uint32_t unapplied;
    uint16_t image_base_bytes;
    uint8_t reserved[6];
    char image_base[MANUAL_IMAGE_BASE_MAX];
    editorial_pub_due pending_due[MANUAL_PENDING_CAP];
    uint8_t pending_used[MANUAL_PENDING_CAP];
    uint32_t pending_count;
    uint32_t wake_s;
} manual_state;

typedef struct manual_emitted {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char payload[MANUAL_EMIT_PAYLOAD_MAX];
} manual_emitted;

typedef struct manual_outcome {
    uint8_t status;
    uint8_t reason;
    uint8_t emit_count;
    uint8_t reserved[5];
    manual_emitted emits[MANUAL_EMIT_MAX];
} manual_outcome;

typedef struct manual_open_req {
    editorial_pub_due due;
    uint8_t approval_hash[ASSIST_HASH_BYTES];
} manual_open_req;

typedef struct manual_link_req {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t now_utc;
    uint32_t person;
    uint16_t url_bytes;
    uint8_t reserved[2];
    const char *url;
} manual_link_req;

typedef struct manual_close_req {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t now_utc;
    uint32_t person;
    uint8_t close_reason;
    uint8_t reserved[3];
} manual_close_req;

typedef struct manual_pack_req {
    uint8_t pub_id[ASSIST_ID_BYTES];
    const post_event *event;
    const editorial_channel_desc *desc;
    const core_str_t *accepted_variants;
    uint8_t language;
    uint8_t show_prices;
    uint8_t accepted_count;
    uint8_t require_variant;
    uint8_t reserved[4];
} manual_pack_req;

typedef struct manual_byte_range {
    size_t offset;
    size_t length;
} manual_byte_range;

typedef struct manual_pack_image {
    uint16_t order;
    uint8_t variant_len;
    uint8_t reserved;
    uint32_t url_offset;
    uint16_t url_len;
    uint8_t pad[2];
    char variant[POST_VARIANT_MAX];
} manual_pack_image;

typedef struct manual_pack_buf {
    char *text_buf;
    size_t text_cap;
    char *url_buf;
    size_t url_cap;
    manual_pack_image *images;
    size_t images_cap;
    post_image_choice *picked;
    size_t picked_cap;
    uint8_t *checklist;
    size_t checklist_cap;
} manual_pack_buf;

typedef struct manual_pack_view {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    uint32_t revision;
    uint8_t channel;
    uint8_t field_count;
    uint8_t image_count;
    uint8_t checklist_count;
    uint8_t refused_reason;
    uint8_t post_status;
    uint8_t post_reason;
    uint8_t approvable;
    uint8_t truncated;
    uint8_t missing_variant;
    uint16_t cut_fields_used;
    uint16_t dropped_parts;
    uint8_t reserved[2];
    uint8_t approval_hash[ASSIST_HASH_BYTES];
    manual_byte_range title;
    manual_byte_range body;
    size_t url_bytes_used;
} manual_pack_view;

typedef struct manual_link_view {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t recorded_utc;
    uint32_t person;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t reserved;
    char url[ASSIST_URL_MAX];
} manual_link_view;

typedef struct manual_pack_summary {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    int64_t due_utc;
    uint64_t opened_seq;
    uint32_t revision;
    uint16_t attempt;
    uint8_t state;
    uint8_t channel;
    uint8_t alerted;
    uint8_t reserved[7];
    uint8_t approval_hash[ASSIST_HASH_BYTES];
} manual_pack_summary;

typedef struct manual_history_view {
    uint8_t pub_id[ASSIST_ID_BYTES];
    int64_t closed_utc;
    uint32_t person;
    uint16_t url_bytes;
    uint8_t channel;
    uint8_t state;
    uint8_t close_reason;
    uint8_t alerted;
    uint8_t reserved[6];
    char url[ASSIST_URL_MAX];
} manual_history_view;

typedef struct manual_summary_page {
    manual_pack_summary *items;
    size_t cap;
    size_t total;
} manual_summary_page;

_Static_assert(sizeof(manual_open_pack) == MANUAL_OPEN_PACK_BYTES, "manual_open_pack is 96 bytes");
_Static_assert(sizeof(manual_history_record) == MANUAL_HISTORY_RECORD_BYTES, "manual_history_record is 552 bytes");
_Static_assert(sizeof(manual_state) == MANUAL_STATE_BYTES, "manual_state is 2,270,568 bytes");
_Static_assert(MANUAL_STATE_BYTES <= EV_MAX_STATE_BYTES, "manual_state fits EV_MAX_STATE_BYTES");
_Static_assert(MANUAL_OPEN_CAP == ASSIST_MANUAL_OPEN_MAX, "open pack cap matches catalog");
_Static_assert(MANUAL_HISTORY_CAP == 4096, "history cap matches publications cap");

extern const ev_module manual_module;

void manual_init(manual_state *state);
__attribute__((warn_unused_result)) bool manual_set_image_base(manual_state *state, const char *base_url, uint16_t base_bytes);

__attribute__((warn_unused_result)) bool manual_pub_key(const uint8_t post_id[ASSIST_ID_BYTES], uint32_t revision, uint8_t channel,
                                                        uint8_t out_key[ASSIST_ID_BYTES]);
__attribute__((warn_unused_result)) bool manual_url_valid(const char *url, uint16_t url_bytes);
__attribute__((warn_unused_result)) const char *manual_close_reason_text(uint8_t close_reason);
__attribute__((warn_unused_result)) const char *manual_refusal_text(uint8_t reason);

__attribute__((warn_unused_result)) bool manual_open(const manual_state *state, const manual_open_req *request, manual_outcome *outcome);
__attribute__((warn_unused_result)) bool manual_pack(const manual_state *state, const manual_pack_req *request, manual_pack_buf *buf,
                                                     manual_pack_view *view);
__attribute__((warn_unused_result)) bool manual_record_link(const manual_state *state, const manual_link_req *request, manual_link_view *answer,
                                                            manual_outcome *outcome);
__attribute__((warn_unused_result)) bool manual_close_unposted(const manual_state *state, const manual_close_req *request, manual_outcome *outcome);

__attribute__((warn_unused_result)) bool manual_fold(manual_state *state, const ev_head *head, const void *payload);

__attribute__((warn_unused_result)) uint32_t manual_open_count(const manual_state *state);
__attribute__((warn_unused_result)) size_t manual_open_list(const manual_state *state, manual_summary_page *page);
__attribute__((warn_unused_result)) bool manual_pack_of(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES], manual_pack_summary *summary);
__attribute__((warn_unused_result)) uint32_t manual_waiting_for_channel(const manual_state *state, uint8_t channel);
__attribute__((warn_unused_result)) bool manual_history_of(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES], manual_history_view *view);

#endif
