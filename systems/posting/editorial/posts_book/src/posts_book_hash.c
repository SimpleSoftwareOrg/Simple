#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posts_book/src/posts_book_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static void fill_entry_content_ref(const posts_state *state, size_t slot, const core_str_t *urls,
                                   posts_content_ref *ref) {
    const posts_entry *entry = &state->entries[slot];
    memset(ref, 0, sizeof *ref);
    ref->text = state->texts[slot];
    ref->text_bytes = entry->text_bytes;
    ref->image_count = entry->image_count;
    ref->images = entry->images;
    ref->image_urls = urls;
    ref->lang[0] = entry->lang[0];
    ref->lang[1] = entry->lang[1];
}

bool posts_entry_hash_legacy(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]) {
    posts_content_ref ref;
    fill_entry_content_ref(state, slot, NULL, &ref);
    return posts_content_hash_legacy(&ref, out);
}

bool posts_entry_hash(const posts_state *state, size_t slot, uint8_t out[EDITORIAL_HASH_BYTES]) {
    core_str_t urls[EDITORIAL_IMAGES_MAX];
    posts_content_ref ref;
    posts_resolve_image_urls(state, &state->entries[slot], urls);
    fill_entry_content_ref(state, slot, urls, &ref);
    return posts_content_hash(&ref, out);
}

bool posts_entry_hash_for(const posts_state *state, size_t slot, uint8_t version,
                          uint8_t out[EDITORIAL_HASH_BYTES]) {
    if (version == POSTS_HASH_V1) return posts_entry_hash_legacy(state, slot, out);
    return posts_entry_hash(state, slot, out);
}

bool posts_post_content_hash(const posts_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                             uint8_t out[EDITORIAL_HASH_BYTES]) {
    posts_slot slot = posts_find_slot(state, post_id);
    if (!slot.found || out == NULL) return false;
    return posts_entry_hash(state, slot.index, out);
}

bool posts_cut_blocks_entry(const posts_entry *entry, const posts_cut_check *check) {
    uint32_t known = POSTS_USED_FIELDS_KNOWN_MASK;
    uint32_t unknown_bits;
    if (check->cut_mask == 0) return false;
    unknown_bits = (uint32_t)check->cut_mask & ~known;
    if (unknown_bits != 0) return true;
    if (check->has_used_fields != 0) return (check->cut_mask & check->used_fields) != 0;
    if (entry != NULL && entry->has_used_fields != 0) return (check->cut_mask & entry->used_fields) != 0;
    return true;
}

bool posts_approval_intact(const posts_state *state, size_t slot) {
    const posts_entry *entry = &state->entries[slot];
    uint8_t computed[EDITORIAL_HASH_BYTES];
    if (entry->approver == 0) return false;
    if (!posts_entry_hash_for(state, slot, entry->hash_version, computed)) return false;
    if (entry->hash_version != POSTS_HASH_V1 &&
        memcmp(computed, entry->content_hash, EDITORIAL_HASH_BYTES) != 0) {
        return false;
    }
    if (entry->hash_version == POSTS_HASH_V3) return posting_approval_covers_content(entry->approved_hash, computed);
    return memcmp(computed, entry->approved_hash, EDITORIAL_HASH_BYTES) == 0;
}
