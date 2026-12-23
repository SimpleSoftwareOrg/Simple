#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    PUB_DERIVE_FUZZ_INPUT_MAX = 1024,
    PUB_DERIVE_FUZZ_VIEW_CAP = 8
};

static unsigned char pub_derive_test_fuzz_post_id[16];
static unsigned char pub_derive_test_fuzz_other_id[16];
static unsigned char pub_derive_test_fuzz_key[16];
static unsigned char pub_derive_test_fuzz_manual[21];
static unsigned char pub_derive_test_fuzz_digest[SHA256_BYTES];
static uint16_t pub_derive_test_fuzz_index[8192];
static publications_record pub_derive_test_fuzz_records[4];
static publications_channel pub_derive_test_fuzz_channels[16];
static publications_channel_view pub_derive_test_fuzz_channel_views[PUB_DERIVE_FUZZ_VIEW_CAP];
static publications_unknown_view pub_derive_test_fuzz_unknown_views[PUB_DERIVE_FUZZ_VIEW_CAP];
static publications_pending pub_derive_test_fuzz_pending;
static char pub_derive_test_fuzz_room[POSTING_PUB_DERIVE_LIVE_TAIL_MAX];
static publications_emitted pub_derive_test_fuzz_emitted;
static unsigned char pub_derive_test_fuzz_event[PUB_DERIVE_FUZZ_INPUT_MAX];
static unsigned char pub_derive_test_fuzz_tail[640];
static unsigned char pub_derive_test_fuzz_url[512];
static char pub_derive_test_fuzz_remote[128];
static char pub_derive_test_fuzz_url_text[512];
static char pub_derive_test_fuzz_lang[2];

static void pub_derive_test_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t pub_derive_test_fuzz_byte(const uint8_t *data, size_t size, size_t offset) {
    return offset < size ? data[offset] : 0u;
}

static uint32_t pub_derive_test_fuzz_u32(const uint8_t *data, size_t size, size_t offset) {
    uint32_t wide = (uint32_t)pub_derive_test_fuzz_byte(data, size, offset);
    wide += (uint32_t)pub_derive_test_fuzz_byte(data, size, offset + 1u) * 256u;
    wide += (uint32_t)pub_derive_test_fuzz_byte(data, size, offset + 2u) * 65536u;
    wide += (uint32_t)pub_derive_test_fuzz_byte(data, size, offset + 3u) * 16777216u;
    return wide;
}

static uint16_t pub_derive_test_fuzz_u16(const uint8_t *data, size_t size, size_t offset) {
    uint32_t wide = (uint32_t)pub_derive_test_fuzz_byte(data, size, offset);
    wide += (uint32_t)pub_derive_test_fuzz_byte(data, size, offset + 1u) * 256u;
    uint16_t value = 0u;
    memcpy(&value, &wide, sizeof value);
    return value;
}

static uint8_t pub_derive_test_fuzz_low_byte(uint32_t value) {
    uint32_t masked = value & 0xFFu;
    uint8_t byte = 0u;
    memcpy(&byte, &masked, sizeof byte);
    return byte;
}

static void pub_derive_test_fuzz_copy(void *dest, size_t cap, const uint8_t *data, size_t size) {
    size_t count = size < cap ? size : cap;
    memset(dest, 0, cap);
    if (count > 0u) memcpy(dest, data, count);
}

static void pub_derive_test_fuzz_check_accepted(const publications_transition *step) {
    pub_derive_test_fuzz_require(step->from_state <= 6u);
    pub_derive_test_fuzz_require(step->to_state >= 1u);
    pub_derive_test_fuzz_require(step->to_state <= 6u);
    if (step->from_state == 0u) pub_derive_test_fuzz_require(step->to_state == 1u);
    if (step->from_state == 3u) pub_derive_test_fuzz_require(step->to_state == 3u);
    if (step->actor == 3u) pub_derive_test_fuzz_require(step->to_state != 1u && step->to_state != 6u);
    if (step->from_state == 4u && step->to_state == 3u) pub_derive_test_fuzz_require(step->is_change == 1u && step->actor == 2u && step->mode == 1u);
    if (step->from_state == 6u) pub_derive_test_fuzz_require(step->actor == 2u);
}

static void pub_derive_test_fuzz_rules(const uint8_t *data, size_t size) {
    publications_transition step = {
        .from_state = pub_derive_test_fuzz_byte(data, size, 0u),
        .to_state = pub_derive_test_fuzz_byte(data, size, 1u),
        .actor = pub_derive_test_fuzz_byte(data, size, 2u),
        .mode = pub_derive_test_fuzz_byte(data, size, 3u),
        .retryable = pub_derive_test_fuzz_byte(data, size, 4u),
        .confirmed = pub_derive_test_fuzz_byte(data, size, 5u),
        .reason = pub_derive_test_fuzz_byte(data, size, 6u),
        .is_change = pub_derive_test_fuzz_byte(data, size, 7u)
    };
    publications_reason result = publications_check_transition(&step);
    if (result == PUB_REASON_OK) pub_derive_test_fuzz_check_accepted(&step);
    const char *text = publications_reason_text((publications_reason)step.reason);
    pub_derive_test_fuzz_require(text != NULL);
    uint8_t catalog = publications_catalog_reason((publications_reason)step.reason);
    pub_derive_test_fuzz_require(catalog == 1u || catalog == 2u || catalog == 3u || catalog == 6u || catalog == 7u);
}

static void pub_derive_test_fuzz_key_and_hash(const uint8_t *data, size_t size) {
    pub_derive_test_fuzz_copy(pub_derive_test_fuzz_post_id, 16u, data, size);
    uint32_t revision = pub_derive_test_fuzz_u32(data, size, 16u);
    uint8_t channel = pub_derive_test_fuzz_byte(data, size, 20u);
    bool key_ok = publications_key(pub_derive_test_fuzz_post_id, revision, channel, pub_derive_test_fuzz_key);
    pub_derive_test_fuzz_require(key_ok == (channel >= 1u && channel <= 16u));
    if (key_ok) {
        memcpy(pub_derive_test_fuzz_manual, pub_derive_test_fuzz_post_id, 16u);
        pub_derive_test_fuzz_manual[16] = pub_derive_test_fuzz_low_byte(revision);
        pub_derive_test_fuzz_manual[17] = pub_derive_test_fuzz_low_byte(revision >> 8u);
        pub_derive_test_fuzz_manual[18] = pub_derive_test_fuzz_low_byte(revision >> 16u);
        pub_derive_test_fuzz_manual[19] = pub_derive_test_fuzz_low_byte(revision >> 24u);
        pub_derive_test_fuzz_manual[20] = channel;
        pub_derive_test_fuzz_require(sha256_of(pub_derive_test_fuzz_manual, 21u, pub_derive_test_fuzz_digest));
        pub_derive_test_fuzz_require(memcmp(pub_derive_test_fuzz_key, pub_derive_test_fuzz_digest, 16u) == 0);
        pub_derive_test_fuzz_require(posting_pub_key_matches(pub_derive_test_fuzz_key, pub_derive_test_fuzz_post_id,
                                                              revision, channel));
    }
    uint32_t mask = pub_derive_test_fuzz_u32(data, size, 24u);
    uint32_t slot = publications_hash_slot(pub_derive_test_fuzz_post_id, mask);
    pub_derive_test_fuzz_require((slot & ~mask) == 0u);
    bool all_zero = publications_all_zero(data, size);
    if (all_zero && size > 0u) pub_derive_test_fuzz_require(data[0] == 0u);
}

static void pub_derive_test_fuzz_index_count_and_slot(const uint8_t *data, size_t size) {
    uint32_t raw_count = pub_derive_test_fuzz_u32(data, size, 0u);
    uint32_t raw_cap = pub_derive_test_fuzz_u32(data, size, 4u);
    uint32_t safe = posting_pub_safe_count(raw_count, raw_cap);
    pub_derive_test_fuzz_require(safe <= raw_cap);
    pub_derive_test_fuzz_require(safe <= raw_count);
    pub_derive_test_fuzz_require(safe == raw_cap || safe == raw_count);
    memset(pub_derive_test_fuzz_records, 0, sizeof pub_derive_test_fuzz_records);
    uint32_t count = pub_derive_test_fuzz_byte(data, size, 8u) % 5u;
    for (uint32_t index = 0u; index < count; index++) {
        pub_derive_test_fuzz_records[index].state = pub_derive_test_fuzz_byte(data, size, 9u + index);
    }
    size_t slot = pub_derive_test_fuzz_byte(data, size, 14u) % 7u;
    bool valid = posting_pub_slot_valid(pub_derive_test_fuzz_records, count, slot);
    bool state_ok = false;
    if (slot < count) state_ok = pub_derive_test_fuzz_records[slot].state >= 1u &&
                                   pub_derive_test_fuzz_records[slot].state <= 6u;
    pub_derive_test_fuzz_require(valid == state_ok);
}

static void pub_derive_test_fuzz_index_find_and_insert(const uint8_t *data, size_t size) {
    memset(pub_derive_test_fuzz_records, 0, sizeof pub_derive_test_fuzz_records);
    pub_derive_test_fuzz_copy(pub_derive_test_fuzz_post_id, 16u, data, size);
    memcpy(pub_derive_test_fuzz_other_id, pub_derive_test_fuzz_post_id, 16u);
    pub_derive_test_fuzz_other_id[0] ^= 0xFFu;
    memcpy(pub_derive_test_fuzz_records[0].pub_id, pub_derive_test_fuzz_post_id, 16u);
    pub_derive_test_fuzz_records[0].state = 1u;
    memset(pub_derive_test_fuzz_index, 0, sizeof pub_derive_test_fuzz_index);
    uint32_t insert_slot = pub_derive_test_fuzz_byte(data, size, 15u) % 4097u;
    bool inserted = posting_pub_index_insert(pub_derive_test_fuzz_index, pub_derive_test_fuzz_post_id, insert_slot);
    pub_derive_test_fuzz_require(inserted == (insert_slot < 4096u));
    uint32_t found = posting_pub_find_slot(pub_derive_test_fuzz_records, pub_derive_test_fuzz_index, 1u,
                                           pub_derive_test_fuzz_post_id);
    pub_derive_test_fuzz_require(found == 0u);
    found = posting_pub_find_slot(pub_derive_test_fuzz_records, pub_derive_test_fuzz_index, 1u,
                                  pub_derive_test_fuzz_other_id);
    pub_derive_test_fuzz_require(found == 65535u);
    if ((pub_derive_test_fuzz_byte(data, size, 16u) & 0x1Fu) == 0u) {
        memset(pub_derive_test_fuzz_index, 0xFF, sizeof pub_derive_test_fuzz_index);
        inserted = posting_pub_index_insert(pub_derive_test_fuzz_index, pub_derive_test_fuzz_post_id, 3u);
        pub_derive_test_fuzz_require(!inserted);
    }
}

static void pub_derive_test_fuzz_slices(const uint8_t *data, size_t size) {
    pub_derive_test_fuzz_copy(pub_derive_test_fuzz_remote, sizeof pub_derive_test_fuzz_remote, data, size);
    pub_derive_test_fuzz_copy(pub_derive_test_fuzz_url_text, sizeof pub_derive_test_fuzz_url_text, data, size);
    uint16_t raw_len = pub_derive_test_fuzz_u16(data, size, 20u);
    uint16_t cap = pub_derive_test_fuzz_u16(data, size, 22u);
    core_str_t slice = posting_pub_bounded_slice(pub_derive_test_fuzz_remote, raw_len, cap);
    pub_derive_test_fuzz_require(slice.ptr == pub_derive_test_fuzz_remote);
    pub_derive_test_fuzz_require(slice.len <= cap);
    pub_derive_test_fuzz_require(slice.len <= raw_len);
    pub_derive_test_fuzz_require(slice.len == (raw_len > cap ? cap : raw_len));
    const char *pointer = (pub_derive_test_fuzz_byte(data, size, 24u) & 1u) ? pub_derive_test_fuzz_remote : NULL;
    uint16_t desk_len = pub_derive_test_fuzz_u16(data, size, 25u);
    uint16_t max_len = pub_derive_test_fuzz_u16(data, size, 27u);
    slice = posting_pub_desk_slice(pointer, desk_len, max_len);
    if (pointer == NULL || desk_len == 0u || desk_len > max_len) {
        pub_derive_test_fuzz_require(slice.ptr == NULL && slice.len == 0u);
    } else {
        pub_derive_test_fuzz_require(slice.ptr == pointer && slice.len == desk_len);
    }
    pub_derive_test_fuzz_copy(pub_derive_test_fuzz_lang, 2u, data, size);
    bool is_bg = posting_pub_desk_is_bg(pub_derive_test_fuzz_lang);
    pub_derive_test_fuzz_require(is_bg == (pub_derive_test_fuzz_lang[0] == 'b' &&
                                           pub_derive_test_fuzz_lang[1] == 'g'));
}

static void pub_derive_test_fuzz_channel_view_builder(const uint8_t *data, size_t size) {
    memset(&pub_derive_test_fuzz_records[0], 0, sizeof pub_derive_test_fuzz_records[0]);
    publications_record *record = &pub_derive_test_fuzz_records[0];
    pub_derive_test_fuzz_copy(pub_derive_test_fuzz_post_id, 16u, data, size);
    memcpy(record->pub_id, pub_derive_test_fuzz_post_id, 16u);
    record->revision = pub_derive_test_fuzz_u32(data, size, 29u);
    record->channel = pub_derive_test_fuzz_byte(data, size, 33u);
    record->state = pub_derive_test_fuzz_byte(data, size, 34u);
    record->confirmed = pub_derive_test_fuzz_byte(data, size, 35u);
    record->remote_id_bytes = pub_derive_test_fuzz_u16(data, size, 36u);
    record->url_bytes = pub_derive_test_fuzz_u16(data, size, 38u);
    publications_channel_view view = posting_pub_channel_view_build(record, pub_derive_test_fuzz_remote,
                                                                    pub_derive_test_fuzz_url_text);
    pub_derive_test_fuzz_require(view.remote_id.len <= 128u);
    pub_derive_test_fuzz_require(view.url.len <= 512u);
    pub_derive_test_fuzz_require(view.remote_id.len == (record->remote_id_bytes > 128u ? 128u : record->remote_id_bytes));
    pub_derive_test_fuzz_require(view.url.len == (record->url_bytes > 512u ? 512u : record->url_bytes));
    pub_derive_test_fuzz_require(memcmp(view.pub_id, record->pub_id, 16u) == 0);
    pub_derive_test_fuzz_require(view.revision == record->revision && view.channel == record->channel);
}

static void pub_derive_test_fuzz_unknown_view_builder(const uint8_t *data, size_t size) {
    memset(&pub_derive_test_fuzz_records[0], 0, sizeof pub_derive_test_fuzz_records[0]);
    publications_record *record = &pub_derive_test_fuzz_records[0];
    record->next_check_utc = (int64_t)pub_derive_test_fuzz_byte(data, size, 40u) * 1000000;
    record->checks_done = pub_derive_test_fuzz_byte(data, size, 41u);
    record->reason = pub_derive_test_fuzz_byte(data, size, 42u);
    record->channel = pub_derive_test_fuzz_byte(data, size, 43u);
    publications_unknown_view unknown = posting_pub_unknown_view_build(record);
    pub_derive_test_fuzz_require(unknown.record == record);
    pub_derive_test_fuzz_require(unknown.next_check_utc == record->next_check_utc);
    pub_derive_test_fuzz_require(unknown.checks_done == record->checks_done);
    pub_derive_test_fuzz_require(unknown.reason == record->reason);
    pub_derive_test_fuzz_require(unknown.channel == record->channel);
}

static void pub_derive_test_fuzz_channel_lookup(const uint8_t *data, size_t size) {
    for (uint32_t index = 0u; index < 16u; index++) {
        pub_derive_test_fuzz_channels[index].channel = (uint8_t)(index + 1u);
        pub_derive_test_fuzz_channels[index].has_desc = pub_derive_test_fuzz_byte(data, size, 44u + index) & 1u;
        pub_derive_test_fuzz_channels[index].outcome_class = pub_derive_test_fuzz_byte(data, size, 60u + index) & 0x0Fu;
    }
    uint8_t channel = pub_derive_test_fuzz_byte(data, size, 76u);
    const publications_channel *found = posting_pub_channel_of(pub_derive_test_fuzz_channels, channel);
    if (channel >= 1u && channel <= 16u) {
        pub_derive_test_fuzz_require(found == &pub_derive_test_fuzz_channels[channel - 1u]);
    } else {
        pub_derive_test_fuzz_require(found == NULL);
    }
    uint8_t outcome = posting_pub_outcome_class(found);
    if (found == NULL || found->has_desc == 0u) {
        pub_derive_test_fuzz_require(outcome == 255u);
    } else {
        pub_derive_test_fuzz_require(outcome == found->outcome_class);
    }
    pub_derive_test_fuzz_require(posting_pub_channel_of(NULL, 1u) == NULL);
    pub_derive_test_fuzz_require(posting_pub_outcome_class(NULL) == 255u);
}

static void pub_derive_test_fuzz_view_insertions(const uint8_t *data, size_t size) {
    size_t cap = pub_derive_test_fuzz_byte(data, size, 77u) % (PUB_DERIVE_FUZZ_VIEW_CAP + 1u);
    size_t written = 0u;
    for (uint32_t index = 0u; index < 3u; index++) {
        publications_channel_view item = {0};
        item.channel = pub_derive_test_fuzz_byte(data, size, 78u + index);
        item.revision = pub_derive_test_fuzz_u32(data, size, 81u + index);
        posting_pub_insert_channel_view(pub_derive_test_fuzz_channel_views, cap, &written, &item);
        pub_derive_test_fuzz_require(written <= cap);
    }
    written = 0u;
    publications_record *record = &pub_derive_test_fuzz_records[0];
    for (uint32_t index = 0u; index < 3u; index++) {
        publications_unknown_view item = posting_pub_unknown_view_build(record);
        item.next_check_utc = (int64_t)pub_derive_test_fuzz_byte(data, size, 85u + index) * 1000000;
        posting_pub_insert_unknown_view(pub_derive_test_fuzz_unknown_views, cap, &written, &item);
        pub_derive_test_fuzz_require(written <= cap);
    }
}

static void pub_derive_test_fuzz_pending_helpers(const uint8_t *data, size_t size) {
    uint16_t tail_len = pub_derive_test_fuzz_byte(data, size, 88u) % 129u;
    uint16_t url_len = pub_derive_test_fuzz_byte(data, size, 89u) % 513u;
    memset(pub_derive_test_fuzz_tail, 0x5A, sizeof pub_derive_test_fuzz_tail);
    memset(pub_derive_test_fuzz_url, 0xA5, sizeof pub_derive_test_fuzz_url);
    memset(&pub_derive_test_fuzz_pending, 0, sizeof pub_derive_test_fuzz_pending);
    posting_pub_slice tail = {pub_derive_test_fuzz_tail, tail_len};
    posting_pub_slice url = {pub_derive_test_fuzz_url, url_len};
    uint32_t total = (uint32_t)tail_len + (uint32_t)url_len;
    posting_pub_fill_chan_live(&pub_derive_test_fuzz_pending, pub_derive_test_fuzz_room, tail, url);
    pub_derive_test_fuzz_require(pub_derive_test_fuzz_pending.tail_len == total);
    pub_derive_test_fuzz_require(pub_derive_test_fuzz_pending.tail_len <= 640u);
    pub_derive_test_fuzz_require(pub_derive_test_fuzz_pending.url_bytes == url_len);
    pub_derive_test_fuzz_require(pub_derive_test_fuzz_pending.confirmed == 1u);
    pub_derive_test_fuzz_require(memcmp(pub_derive_test_fuzz_room, pub_derive_test_fuzz_tail, tail_len) == 0);
    pub_derive_test_fuzz_require(memcmp(pub_derive_test_fuzz_room + tail_len, pub_derive_test_fuzz_url, url_len) == 0);
    pub_derive_test_fuzz_pending.tail_len = pub_derive_test_fuzz_u16(data, size, 90u);
    uint16_t remote_len = posting_pub_pending_remote_len(&pub_derive_test_fuzz_pending, url_len);
    uint32_t difference = (uint32_t)pub_derive_test_fuzz_pending.tail_len - (uint32_t)url_len;
    uint16_t expected_len = 0u;
    memcpy(&expected_len, &difference, sizeof expected_len);
    pub_derive_test_fuzz_require(remote_len == expected_len);
}

static void pub_derive_test_fuzz_write_fixed(const uint8_t *data, size_t size) {
    memset(pub_derive_test_fuzz_event, 0x3C, sizeof pub_derive_test_fuzz_event);
    memset(&pub_derive_test_fuzz_emitted, 0xAA, sizeof pub_derive_test_fuzz_emitted);
    uint32_t event_len = (uint32_t)pub_derive_test_fuzz_byte(data, size, 92u) * 4u;
    uint16_t kind = pub_derive_test_fuzz_u16(data, size, 93u);
    posting_pub_write_fixed(&pub_derive_test_fuzz_emitted, kind, pub_derive_test_fuzz_event, event_len);
    if (event_len <= 680u) {
        pub_derive_test_fuzz_require(pub_derive_test_fuzz_emitted.kind == kind);
        pub_derive_test_fuzz_require(pub_derive_test_fuzz_emitted.len == event_len);
        pub_derive_test_fuzz_require(memcmp(pub_derive_test_fuzz_emitted.payload,
                                            pub_derive_test_fuzz_event, event_len) == 0);
    } else {
        pub_derive_test_fuzz_require(pub_derive_test_fuzz_emitted.kind == 0u);
        pub_derive_test_fuzz_require(pub_derive_test_fuzz_emitted.len == 0u);
    }
}

static void pub_derive_test_fuzz_bump_and_actor(const uint8_t *data, size_t size) {
    uint32_t counter = pub_derive_test_fuzz_u32(data, size, 95u);
    uint32_t initial = counter;
    posting_pub_bump_counter(&counter);
    if (initial == 4294967295u) {
        pub_derive_test_fuzz_require(counter == 4294967295u);
    } else {
        pub_derive_test_fuzz_require(counter == initial + 1u);
    }
    uint8_t actor = pub_derive_test_fuzz_byte(data, size, 99u);
    uint8_t mapped = posting_pub_flight_actor_map(actor);
    if (actor == 1u) {
        pub_derive_test_fuzz_require(mapped == 1u);
    } else if (actor == 2u) {
        pub_derive_test_fuzz_require(mapped == 3u);
    } else {
        pub_derive_test_fuzz_require(mapped == 0u);
    }
}

static void pub_derive_test_fuzz_wait_predicate(const uint8_t *data, size_t size) {
    memset(&pub_derive_test_fuzz_records[0], 0, sizeof pub_derive_test_fuzz_records[0]);
    publications_record *record = &pub_derive_test_fuzz_records[0];
    record->state = pub_derive_test_fuzz_byte(data, size, 100u);
    record->mode = pub_derive_test_fuzz_byte(data, size, 101u);
    record->retryable = pub_derive_test_fuzz_byte(data, size, 102u);
    record->confirmed = pub_derive_test_fuzz_byte(data, size, 103u);
    uint8_t reason = pub_derive_test_fuzz_byte(data, size, 104u);
    bool wait_ok = posting_pub_wait_allowed_in_fold(record, reason);
    if (record->state == 1u) {
        bool expected_wait = record->mode == 2u || (record->mode == 3u && reason == 5u);
        pub_derive_test_fuzz_require(wait_ok == expected_wait);
    } else if (record->state == 2u) {
        pub_derive_test_fuzz_require(wait_ok == (record->mode == 3u));
    } else if (record->state == 4u || record->state == 5u) {
        pub_derive_test_fuzz_require(wait_ok);
    } else {
        pub_derive_test_fuzz_require(!wait_ok);
    }
}

static void pub_derive_test_fuzz_move_step(const uint8_t *data, size_t size) {
    publications_record *record = &pub_derive_test_fuzz_records[0];
    uint8_t to_state = pub_derive_test_fuzz_byte(data, size, 105u);
    uint8_t actor = pub_derive_test_fuzz_byte(data, size, 106u);
    uint8_t confirmed = pub_derive_test_fuzz_byte(data, size, 107u);
    publications_reason move_result = posting_pub_check_move_step(record, to_state, actor, confirmed);
    if (move_result == PUB_REASON_OK) {
        pub_derive_test_fuzz_require(record->state <= 6u);
        pub_derive_test_fuzz_require(to_state >= 1u && to_state <= 6u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t bound = size < PUB_DERIVE_FUZZ_INPUT_MAX ? size : PUB_DERIVE_FUZZ_INPUT_MAX;
    if (bound > 0u) memcpy(pub_derive_test_fuzz_event, data, bound);
    pub_derive_test_fuzz_rules(data, size);
    pub_derive_test_fuzz_key_and_hash(data, size);
    pub_derive_test_fuzz_index_count_and_slot(data, size);
    pub_derive_test_fuzz_index_find_and_insert(data, size);
    pub_derive_test_fuzz_slices(data, size);
    pub_derive_test_fuzz_channel_view_builder(data, size);
    pub_derive_test_fuzz_unknown_view_builder(data, size);
    pub_derive_test_fuzz_channel_lookup(data, size);
    pub_derive_test_fuzz_view_insertions(data, size);
    pub_derive_test_fuzz_pending_helpers(data, size);
    pub_derive_test_fuzz_write_fixed(data, size);
    pub_derive_test_fuzz_bump_and_actor(data, size);
    pub_derive_test_fuzz_wait_predicate(data, size);
    pub_derive_test_fuzz_move_step(data, size);
    return 0;
}
