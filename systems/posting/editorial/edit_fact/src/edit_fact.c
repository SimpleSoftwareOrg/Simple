#include <stddef.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/edit_fact/edit_fact.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"

bool edit_fact_text_matches(const unsigned char *blob, uint32_t blob_bytes,
                            const editorial_posting_edit_blob *event, uint8_t *out_reason) {
    uint8_t digest[SHA256_BYTES];
    if (event->text_bytes == 0) {
        if (!sha256_of("", 0, digest) || memcmp(digest, event->blob_hash, SHA256_BYTES) != 0) {
            *out_reason = POSTING_REASON_BLOB_MISMATCH;
            return false;
        }
        return true;
    }
    if (blob == NULL || blob_bytes != event->text_bytes) {
        *out_reason = POSTING_REASON_BLOB_MISSING;
        return false;
    }
    if (!sha256_of(blob, blob_bytes, digest) || memcmp(digest, event->blob_hash, SHA256_BYTES) != 0) {
        *out_reason = POSTING_REASON_BLOB_MISMATCH;
        return false;
    }
    return true;
}

void edit_fact_copy_identity(editorial_post_drafted *dst, const posts_entry *entry) {
    memcpy(dst->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(dst->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    dst->event_start_utc = entry->event_start_utc;
    dst->channel = entry->channel;
    dst->brand = entry->brand;
    dst->kind = entry->kind;
    dst->lang[0] = entry->lang[0];
    dst->lang[1] = entry->lang[1];
    dst->origin = EDITORIAL_ORIGIN_PERSON;
    memcpy(dst->source_hash, entry->source_hash, EDITORIAL_HASH_BYTES);
}

_Static_assert(offsetof(editorial_draft_wanted, actor) == sizeof(editorial_post_drafted),
               "editorial_draft_wanted starts with editorial_post_drafted");

void edit_fact_pack(editorial_draft_wanted *wanted, const editorial_post_drafted *fact) {
    memset(wanted, 0, sizeof *wanted);
    memcpy(wanted, fact, sizeof *fact);
    wanted->actor = POSTS_ACTOR_PERSON;
}

void edit_fact_again(editorial_post_drafted *draft, const posts_entry *entry, uint32_t person) {
    *draft = (editorial_post_drafted){.revision = entry->revision + 1u, .editor = person, .text_bytes = entry->text_bytes,
                                      .image_count = entry->image_count};
    edit_fact_copy_identity(draft, entry);
    memcpy(draft->images, entry->images, EDITORIAL_IMAGES_BYTES);
}

