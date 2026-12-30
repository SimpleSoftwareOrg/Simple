#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/switch_source/src/switch_source_internal.h"

enum {
    SWITCH_SOURCE_PLACE_KIND_AND_LENGTH = 2,
    SWITCH_SOURCE_PLACE_ROOM = POSTING_ROUTE_IDS * (SWITCH_SOURCE_PLACE_KIND_AND_LENGTH + POSTING_ROUTE_ID_BYTES) + 1
};

static bool switch_source_place_digest(const posting_route_ids *ids, uint8_t account,
                                       uint8_t digest[SHA256_BYTES]) {
    uint8_t joined[SWITCH_SOURCE_PLACE_ROOM] = {0};
    size_t used = 1u;
    joined[0] = account;
    for (uint8_t kind = 1u; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        const core_str_t value = posting_route_id_of(ids, kind);
        uint8_t length = 0;
        if (value.len == 0u || value.len > POSTING_ROUTE_ID_BYTES) continue;
        if (used + SWITCH_SOURCE_PLACE_KIND_AND_LENGTH + value.len > sizeof joined) continue;
        memcpy(&length, &value.len, 1u);
        joined[used] = kind;
        joined[used + 1u] = length;
        memcpy(joined + used + SWITCH_SOURCE_PLACE_KIND_AND_LENGTH, value.ptr, length);
        used += SWITCH_SOURCE_PLACE_KIND_AND_LENGTH + length;
    }
    return sha256_of(joined, used, digest);
}

static uint64_t switch_source_place_value(const posting_route_ids *ids, uint8_t account) {
    uint8_t digest[SHA256_BYTES];
    if (ids == NULL || !posting_route_names_place(ids)) return 0u;
    if (!switch_source_place_digest(ids, account, digest)) return 0u;
    return core_load_be64(digest);
}

static uint64_t switch_source_place_of_post(const switch_source_facts *source, const posting_book_post *post) {
    const posting_content_state *content = source->goes->content;
    const posting_route_subject subject = posting_event_book_subject(content->events, post);
    const posting_route_ids *ids = posting_route_ids_for(&content->places, &subject);
    const uint8_t account = posting_route_account_of(&content->places, source->channel);
    return switch_source_place_value(ids, account);
}

static uint64_t switch_source_place_of_pub(const switch_source_facts *source, const uint8_t *pub_id) {
    const posting_content_state *content = source->goes->content;
    uint32_t slot;
    const posting_route_ids *ids;
    uint8_t account;
    if (pub_id == NULL) return 0u;
    slot = posting_book_find_pub(content->pubs, pub_id);
    if (slot >= POSTING_CONTENT_PUBS_CAP) return 0u;
    ids = posting_book_sent_place(&content->pubs[slot]);
    if (ids == NULL) return 0u;
    account = ids->is_test != 0u ? POSTING_ROUTE_ACCOUNT_TEST : POSTING_ROUTE_ACCOUNT_LIVE;
    return switch_source_place_value(ids, account);
}

uint64_t switch_source_place_sum(const switch_source_thing *thing) {
    if (thing == NULL || thing->source == NULL) return 0u;
    if (thing->kind == SWITCH_LIST_DELETION) return switch_source_place_of_pub(thing->source, thing->pub_id);
    if (thing->post == NULL) return 0u;
    return switch_source_place_of_post(thing->source, thing->post);
}
