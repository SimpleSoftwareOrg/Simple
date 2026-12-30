#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    APPROVAL_TAG_BYTES = 9,
    APPROVAL_PART_CONTENT = 1,
    APPROVAL_PART_AROUND = 2,
    APPROVAL_CONTENT_JOIN_BYTES = 42,
    APPROVAL_AROUND_JOIN_BYTES = 126
};

static const uint8_t APPROVAL_TAG[APPROVAL_TAG_BYTES] = {'P', 'O', 'S', 'T', 'H', 'A', 'S', 'H', 3u};

static const uint8_t APPROVAL_NO_EVENT_MARK[POSTING_APPROVAL_MARK_BYTES] = {'N', 'O', 'E', 'V', 'N', 'T', 0u, 0u};

typedef struct approval_join {
    uint8_t bytes[APPROVAL_AROUND_JOIN_BYTES];
    size_t used;
} approval_join;

static void approval_put(approval_join *join, const void *bytes, size_t count) {
    if (count > sizeof join->bytes - join->used) return;
    memcpy(join->bytes + join->used, bytes, count);
    join->used += count;
}

static void approval_put_byte(approval_join *join, uint8_t value) {
    approval_put(join, &value, 1u);
}

static void approval_put_time(approval_join *join, int64_t value) {
    uint8_t bytes[sizeof value];
    core_store_le64(bytes, (uint64_t)value);
    approval_put(join, bytes, sizeof bytes);
}

static bool approval_put_text(approval_join *join, core_str_t text) {
    uint8_t digest[SHA256_BYTES];
    if (text.ptr == NULL && text.len > 0) return false;
    if (!sha256_of(text.len > 0 ? text.ptr : "", text.len, digest)) return false;
    approval_put(join, digest, sizeof digest);
    return true;
}

static void approval_begin(approval_join *join, uint8_t part, const uint8_t *content) {
    memset(join, 0, sizeof *join);
    approval_put(join, APPROVAL_TAG, sizeof APPROVAL_TAG);
    approval_put_byte(join, part);
    approval_put(join, content, POSTING_APPROVAL_CONTENT_BYTES);
}

static bool approval_half(const approval_join *join, size_t expected, uint8_t out[POSTING_APPROVAL_HALF_BYTES]) {
    uint8_t digest[SHA256_BYTES];
    if (join->used != expected || !sha256_of(join->bytes, join->used, digest)) return false;
    memcpy(out, digest, POSTING_APPROVAL_HALF_BYTES);
    return true;
}

static bool approval_content_half(const uint8_t *content, uint8_t out[POSTING_APPROVAL_HALF_BYTES]) {
    approval_join join;
    approval_begin(&join, APPROVAL_PART_CONTENT, content);
    return approval_half(&join, APPROVAL_CONTENT_JOIN_BYTES, out);
}

static bool approval_around_half(const posting_approval_facts *facts, uint8_t out[POSTING_APPROVAL_HALF_BYTES]) {
    bool sends = facts->sends_event != 0 && facts->has_event != 0;
    approval_join join;
    approval_begin(&join, APPROVAL_PART_AROUND, facts->content);
    approval_put_byte(&join, facts->button_status);
    approval_put_byte(&join, core_at_most_u8(facts->button.len, POSTING_BUTTON_ADDRESS_MAX));
    if (!approval_put_text(&join, facts->button)) return false;
    approval_put_byte(&join, facts->has_event != 0 ? 1u : 0u);
    approval_put_time(&join, facts->has_event != 0 ? facts->start_utc : 0);
    approval_put_byte(&join, sends ? 1u : 0u);
    if (!approval_put_text(&join, sends ? facts->title : (core_str_t){NULL, 0})) return false;
    approval_put_time(&join, sends ? facts->end_utc : 0);
    return approval_half(&join, APPROVAL_AROUND_JOIN_BYTES, out);
}

bool posting_approval_hash(const posting_approval_facts *facts, uint8_t out[POSTING_APPROVAL_HASH_BYTES]) {
    if (facts == NULL || out == NULL || facts->content == NULL) return false;
    if (facts->button.len > POSTING_BUTTON_ADDRESS_MAX || facts->title.len > POSTING_APPROVAL_TITLE_MAX) return false;
    if (!approval_content_half(facts->content, out)) return false;
    return approval_around_half(facts, out + POSTING_APPROVAL_HALF_BYTES);
}

bool posting_approval_around(const posting_approval_facts *facts, uint8_t out[POSTING_APPROVAL_HALF_BYTES]) {
    posting_approval_facts whole;
    if (facts == NULL || out == NULL || facts->content == NULL) return false;
    if (facts->button.len > POSTING_BUTTON_ADDRESS_MAX || facts->title.len > POSTING_APPROVAL_TITLE_MAX) return false;
    whole = *facts;
    whole.sends_event = 1u;
    return approval_around_half(&whole, out);
}

bool posting_approval_covers_content(const uint8_t hash[POSTING_APPROVAL_HASH_BYTES],
                                     const uint8_t content[POSTING_APPROVAL_CONTENT_BYTES]) {
    uint8_t half[POSTING_APPROVAL_HALF_BYTES];
    if (hash == NULL || content == NULL || !approval_content_half(content, half)) return false;
    return memcmp(hash, half, sizeof half) == 0;
}

void posting_approval_mark_no_event(uint8_t event_id[POSTING_APPROVAL_ID_BYTES]) {
    if (event_id != NULL) memcpy(event_id, APPROVAL_NO_EVENT_MARK, sizeof APPROVAL_NO_EVENT_MARK);
}

bool posting_approval_has_no_event(const uint8_t event_id[POSTING_APPROVAL_ID_BYTES]) {
    return event_id != NULL && memcmp(event_id, APPROVAL_NO_EVENT_MARK, sizeof APPROVAL_NO_EVENT_MARK) == 0;
}
