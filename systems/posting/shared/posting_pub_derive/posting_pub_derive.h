#ifndef SYSTEMS_POSTING_SHARED_POSTING_PUB_DERIVE_POSTING_PUB_DERIVE_H
#define SYSTEMS_POSTING_SHARED_POSTING_PUB_DERIVE_POSTING_PUB_DERIVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

enum {
    POSTING_PUB_DERIVE_ID_BYTES = 16,
    POSTING_PUB_DERIVE_CHANNELS_MAX = 16,
    POSTING_PUB_DERIVE_KEY_INPUT_BYTES = 16 + 4 + 1,
    POSTING_PUB_DERIVE_RECORD_BYTES = 120,
    POSTING_PUB_DERIVE_CAP = 4096,
    POSTING_PUB_DERIVE_INDEX_SLOTS = 8192,
    POSTING_PUB_DERIVE_REMOTE_ID_MAX = 128,
    POSTING_PUB_DERIVE_URL_MAX = 512,
    POSTING_PUB_DERIVE_PUB_LIVE_BYTES = 40,
    POSTING_PUB_DERIVE_LIVE_TAIL_MAX = 640,
    POSTING_PUB_DERIVE_EMITTED_PAYLOAD_BYTES = 40 + 640,
    POSTING_PUB_DERIVE_DUE_STATE = 1,
    POSTING_PUB_DERIVE_IN_FLIGHT_STATE = 2,
    POSTING_PUB_DERIVE_LIVE_STATE = 3,
    POSTING_PUB_DERIVE_FAILED_STATE = 4,
    POSTING_PUB_DERIVE_UNKNOWN_STATE = 5,
    POSTING_PUB_DERIVE_WAITS_PERSON_STATE = 6,
    POSTING_PUB_DERIVE_NO_CALL = 0,
    POSTING_PUB_DERIVE_MODE_API = 1,
    POSTING_PUB_DERIVE_MODE_MANUAL = 2,
    POSTING_PUB_DERIVE_MODE_DESK = 3,
    POSTING_PUB_DERIVE_FLIGHT_ACTOR_SYSTEM = 1,
    POSTING_PUB_DERIVE_FLIGHT_ACTOR_WORKER = 2,
    POSTING_PUB_DERIVE_PUB_ACTOR_SYSTEM = 1,
    POSTING_PUB_DERIVE_PUB_ACTOR_WORKER = 3,
    POSTING_PUB_DERIVE_WAIT_UNKNOWN = 2,
    POSTING_PUB_DERIVE_WAIT_DESK_CONTENT = 5,
    POSTING_PUB_DERIVE_NO_SLOT = 0xFFFF,
    POSTING_PUB_DERIVE_NO_CLASS = 0xFF
};

typedef struct publications_record {
    uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES];
    uint8_t post_id[POSTING_PUB_DERIVE_ID_BYTES];
    int64_t due_utc;
    int64_t deadline_utc;
    int64_t live_utc;
    int64_t next_check_utc;
    uint64_t call_seq;
    int64_t created_us;
    int64_t changed_us;
    uint32_t revision;
    uint32_t call;
    uint32_t person;
    uint16_t attempt;
    uint16_t http_status;
    uint16_t remote_id_bytes;
    uint16_t url_bytes;
    uint16_t text_bytes;
    uint8_t state;
    uint8_t channel;
    uint8_t mode;
    uint8_t actor;
    uint8_t confirmed;
    uint8_t outcome;
    uint8_t retryable;
    uint8_t reason;
    uint8_t checks_done;
    uint8_t offer;
    uint8_t is_number_typed;
    uint8_t is_number_answered;
    uint8_t reserved[6];
} publications_record;

typedef struct publications_channel {
    uint8_t channel;
    uint8_t mode;
    uint8_t outcome_class;
    uint8_t enabled;
    uint8_t has_desc;
    uint8_t mode_said;
    uint8_t reserved[2];
} publications_channel;

typedef struct publications_pending {
    uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES];
    int64_t time_utc;
    int64_t deadline_utc;
    uint64_t call_seq;
    uint32_t call;
    uint32_t person;
    uint16_t attempt;
    uint16_t http_status;
    uint16_t tail_len;
    uint8_t op_kind;
    uint8_t channel;
    uint8_t outcome;
    uint8_t reason;
    uint8_t retryable;
    uint8_t confirmed;
    uint8_t actor;
    uint8_t used;
    uint16_t url_bytes;
} publications_pending;

typedef struct posting_pub_slice {
    const unsigned char *bytes;
    uint32_t len;
} posting_pub_slice;

typedef struct publications_channel_view {
    uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES];
    core_str_t remote_id;
    core_str_t url;
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
    uint8_t confirmed;
    uint8_t reserved;
} publications_channel_view;

typedef struct publications_unknown_view {
    const publications_record *record;
    int64_t next_check_utc;
    uint8_t checks_done;
    uint8_t reason;
    uint8_t channel;
    uint8_t reserved[5];
} publications_unknown_view;

typedef struct publications_emitted {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char payload[POSTING_PUB_DERIVE_EMITTED_PAYLOAD_BYTES];
} publications_emitted;

__attribute__((warn_unused_result)) bool publications_unclear(const publications_record *record);
__attribute__((warn_unused_result)) bool publications_all_zero(const void *bytes, size_t count);
__attribute__((warn_unused_result)) bool publications_key(const uint8_t post_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t revision, uint8_t channel,
                                                          uint8_t out_key[POSTING_PUB_DERIVE_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_pub_key_matches(const uint8_t expected[POSTING_PUB_DERIVE_ID_BYTES],
                                                                 const uint8_t post_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t revision, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t publications_hash_slot(const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t mask);

__attribute__((warn_unused_result)) uint32_t posting_pub_safe_count(uint32_t raw_count, uint32_t cap);
__attribute__((warn_unused_result)) bool posting_pub_slot_valid(const publications_record *records, uint32_t count, size_t slot);
__attribute__((warn_unused_result)) uint32_t posting_pub_find_slot(const publications_record *records, const uint16_t *index, uint32_t count,
                                                                   const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_pub_index_insert(uint16_t *index, const uint8_t pub_id[POSTING_PUB_DERIVE_ID_BYTES], uint32_t slot);

__attribute__((warn_unused_result)) core_str_t posting_pub_bounded_slice(const char *bytes, uint16_t raw_len, uint16_t cap);
__attribute__((warn_unused_result)) core_str_t posting_pub_desk_slice(const char *ptr, uint16_t len, uint16_t max_len);
__attribute__((warn_unused_result)) bool posting_pub_desk_is_bg(const char *lang);
__attribute__((warn_unused_result)) publications_channel_view posting_pub_channel_view_build(const publications_record *record,
                                                                                             const char *remote_ids, const char *urls);
__attribute__((warn_unused_result)) publications_unknown_view posting_pub_unknown_view_build(const publications_record *record);
__attribute__((warn_unused_result)) const publications_channel *posting_pub_channel_of(const publications_channel *channels, uint8_t channel);
__attribute__((warn_unused_result)) uint8_t posting_pub_outcome_class(const publications_channel *found);
void posting_pub_insert_channel_view(publications_channel_view *out, size_t cap, size_t *written,
                                     const publications_channel_view *item);
void posting_pub_insert_unknown_view(publications_unknown_view *out, size_t cap, size_t *written,
                                     const publications_unknown_view *item);

__attribute__((warn_unused_result)) uint16_t posting_pub_pending_remote_len(const publications_pending *item, uint16_t url_len);
void posting_pub_fill_chan_live(publications_pending *slot, char *room, posting_pub_slice tail, posting_pub_slice url);
void posting_pub_write_fixed(publications_emitted *emitted, uint16_t kind, const void *event, uint32_t len);
void posting_pub_bump_counter(uint32_t *counter);
__attribute__((warn_unused_result)) uint8_t posting_pub_flight_actor_map(uint8_t flight_actor);
__attribute__((warn_unused_result)) bool posting_pub_is_unsent(const publications_record *record);
__attribute__((warn_unused_result)) bool posting_pub_wait_allowed_in_fold(const publications_record *record, uint8_t reason);
__attribute__((warn_unused_result)) publications_reason posting_pub_check_move_step(const publications_record *record, uint8_t to_state,
                                                                                    uint8_t actor, uint8_t confirmed);

#endif
