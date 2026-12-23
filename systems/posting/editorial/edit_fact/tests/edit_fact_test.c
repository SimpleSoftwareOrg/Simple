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

CTEST_SUITE("edit_fact",
            {"a_new_revision_keeps_what_the_post_is", t_a_new_revision_keeps_what_the_post_is},
            {"only_the_named_text_is_taken", t_only_the_named_text_is_taken})
