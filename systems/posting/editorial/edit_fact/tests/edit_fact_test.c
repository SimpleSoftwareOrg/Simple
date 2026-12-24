#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/edit_fact/edit_fact.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"

static void t_a_new_revision_keeps_what_the_post_is(ctest_t *test) {
    static posts_entry entry;
    static editorial_post_drafted fact;
    static editorial_draft_wanted wanted;
    entry = (posts_entry){.event_start_utc = 1000, .channel = 3u, .brand = 2u, .kind = 1u, .lang = {'b', 'g'}};
    fact = (editorial_post_drafted){.revision = 7u};
    entry.post_id[0] = 11u;
    entry.event_id[0] = 12u;
    entry.source_hash[0] = 13u;
    edit_fact_copy_identity(&fact, &entry);
    edit_fact_pack(&wanted, &fact);
    CHECK(test, memcmp(&wanted, &fact, sizeof fact) == 0);
    CHECK_EQ_U64(test, wanted.actor, POSTS_ACTOR_PERSON);
    CHECK_EQ_U64(test, fact.post_id[0], 11u);
    CHECK_EQ_U64(test, fact.event_id[0], 12u);
    CHECK_EQ_U64(test, fact.source_hash[0], 13u);
    CHECK_EQ_I64(test, fact.event_start_utc, 1000);
    CHECK_EQ_U64(test, fact.channel, 3u);
    CHECK_EQ_U64(test, fact.brand, 2u);
    CHECK_EQ_U64(test, fact.kind, 1u);
    CHECK(test, memcmp(fact.lang, "bg", 2u) == 0);
    CHECK_EQ_U64(test, fact.origin, EDITORIAL_ORIGIN_PERSON);
    CHECK_EQ_U64(test, fact.revision, 7u);
}

static uint8_t reason_for(const char *stored, uint32_t bytes, const char *named, uint16_t named_bytes) {
    editorial_posting_edit_blob event = {.text_bytes = named_bytes};
    uint8_t reason = POSTING_REASON_OK;
    if (!sha256_of(named, event.text_bytes, event.blob_hash)) return UINT8_MAX;
    (void)edit_fact_text_matches((const unsigned char *)stored, bytes, &event, &reason);
    return reason;
}

static void t_only_the_named_text_is_taken(ctest_t *test) {
    editorial_posting_edit_blob empty = {0};
    uint8_t reason = POSTING_REASON_OK;
    CHECK_EQ_U64(test, reason_for("words", 5u, "words", 5u), POSTING_REASON_OK);
    CHECK_EQ_U64(test, reason_for("", 0u, "", 0u), POSTING_REASON_OK);
    CHECK_EQ_U64(test, reason_for(NULL, 5u, "words", 5u), POSTING_REASON_BLOB_MISSING);
    CHECK_EQ_U64(test, reason_for("word", 4u, "words", 5u), POSTING_REASON_BLOB_MISSING);
    CHECK_EQ_U64(test, reason_for("wordz", 5u, "words", 5u), POSTING_REASON_BLOB_MISMATCH);
    CHECK(test, !edit_fact_text_matches(NULL, 0u, &empty, &reason));
    CHECK_EQ_U64(test, reason, POSTING_REASON_BLOB_MISMATCH);
}

static void t_an_edit_brings_its_own_text_and_pictures(ctest_t *test) {
    static posts_entry entry;
    static editorial_post_drafted fact;
    static editorial_posting_edit_blob event;
    entry = (posts_entry){.channel = 3u, .image_count = 2u, .images = {5u}};
    entry.post_id[0] = 11u;
    event = (editorial_posting_edit_blob){.revision = 8u, .text_bytes = 40u, .image_count = 1u, .images = {6u}, .call.ticket.person = 9u};
    edit_fact_of_edit(&fact, &event, &entry);
    CHECK(test, fact.post_id[0] == 11u && fact.channel == 3u && fact.revision == 8u && fact.editor == 9u && fact.text_bytes == 40u);
    CHECK(test, fact.image_count == 2u && fact.images[0] == 5u);
    event.has_images = 1u;
    edit_fact_of_edit(&fact, &event, &entry);
    CHECK(test, fact.image_count == 1u && fact.images[0] == 6u);
}

static void t_an_edit_ends_the_approval(ctest_t *test) {
    static posts_entry entry;
    editorial_post_stale stale;
    entry = (posts_entry){.revision = 4u};
    entry.post_id[0] = 11u;
    stale = edit_fact_stale(&entry, 77u);
    CHECK(test, stale.post_id[0] == 11u && stale.revision == 4u && stale.cause_event_seq == 77u);
    CHECK_EQ_U64(test, stale.reason, EDITORIAL_STALE_PERSON_EDITS);
}

static void t_the_same_text_again_is_the_next_revision(ctest_t *test) {
    static posts_entry entry;
    static editorial_post_drafted draft;
    entry = (posts_entry){.revision = 4u, .text_bytes = 9u, .image_count = 2u, .channel = 3u};
    entry.post_id[0] = 11u;
    entry.images[1] = 12u;
    edit_fact_again(&draft, &entry, 31u);
    CHECK_EQ_U64(test, draft.revision, 5u);
    CHECK_EQ_U64(test, draft.editor, 31u);
    CHECK_EQ_U64(test, draft.text_bytes, 9u);
    CHECK_EQ_U64(test, draft.image_count, 2u);
    CHECK_EQ_U64(test, draft.channel, 3u);
    CHECK_EQ_U64(test, draft.post_id[0], 11u);
    CHECK(test, memcmp(draft.images, entry.images, EDITORIAL_IMAGES_BYTES) == 0);
}

static void t_an_approval_is_asked_for_the_person_and_the_text(ctest_t *test) {
    editorial_post_approved fact = {.revision = 6u, .person = 31u};
    editorial_approve_wanted wanted;
    fact.post_id[0] = 11u;
    fact.content_hash[31] = 12u;
    edit_fact_approval(&wanted, &fact);
    CHECK_EQ_U64(test, wanted.revision, 6u);
    CHECK_EQ_U64(test, wanted.person, 31u);
    CHECK_EQ_U64(test, wanted.actor, POSTS_ACTOR_PERSON);
    CHECK(test, memcmp(wanted.post_id, fact.post_id, EDITORIAL_ID_BYTES) == 0);
    CHECK(test, memcmp(wanted.content_hash, fact.content_hash, EDITORIAL_HASH_BYTES) == 0);
}

CTEST_SUITE("edit_fact",
            {"the_same_text_again_is_the_next_revision", t_the_same_text_again_is_the_next_revision},
            {"an_approval_is_asked_for_the_person_and_the_text", t_an_approval_is_asked_for_the_person_and_the_text},
            {"a_new_revision_keeps_what_the_post_is", t_a_new_revision_keeps_what_the_post_is},
            {"only_the_named_text_is_taken", t_only_the_named_text_is_taken},
            {"an_edit_brings_its_own_text_and_pictures", t_an_edit_brings_its_own_text_and_pictures},
            {"an_edit_ends_the_approval", t_an_edit_ends_the_approval})
