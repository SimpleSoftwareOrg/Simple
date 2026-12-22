#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

static const char *const pub_rules_test_reason_texts[23] = {
    "",
    "invalid publication request",
    "actor is not allowed to perform this transition",
    "a worker cannot move a publication to due or waits for a person",
    "transition is not allowed from the current publication state",
    "an unknown publication moves only by read-back, escalation, or a person",
    "a live publication cannot leave the live state",
    "a non-retryable failed publication cannot be retried by the system",
    "the system can update a live publication only when confirmed",
    "a manual channel publication cannot enter in-flight",
    "only a manual channel publication moves directly from due to waits for a person",
    "channel is outside 1 to 16",
    "channel does not match the stored publication",
    "publication id does not match post, revision, and channel",
    "publication does not exist",
    "publications list is full",
    "field value is outside catalog bounds",
    "text tail exceeds catalog limit",
    "publication already exists for this post revision and channel",
    "publication mode is outside 1 to 3",
    "attempt count is outside catalog bounds",
    "post id is empty",
    "post revision must be at least 1"
};

static const uint8_t pub_rules_test_catalog_codes[23] = {
    6u, 7u, 6u, 6u, 6u, 6u, 6u, 6u, 6u, 6u, 6u, 2u, 6u, 7u, 6u, 1u, 7u, 3u, 6u, 7u, 7u, 7u, 7u
};

static void t_pub_rules_state_and_actor_constants_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_PUB_RULES_DUE_STATE, 1);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_IN_FLIGHT_STATE, 2);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_LIVE_STATE, 3);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_FAILED_STATE, 4);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_UNKNOWN_STATE, 5);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_WAITS_PERSON_STATE, 6);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_MODE_API, 1);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_MODE_MANUAL, 2);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_MODE_DESK, 3);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_ACTOR_SYSTEM, 1);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_ACTOR_PERSON, 2);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_ACTOR_WORKER, 3);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_WAIT_DESK_CONTENT, 5);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_REJECTED_FULL, 1);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_REJECTED_BAD_CHANNEL, 2);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_REJECTED_TOO_LONG, 3);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, 6);
    CHECK_EQ_U64(test, POSTING_PUB_RULES_REJECTED_BAD_RULE, 7);
}

static void t_pub_rules_reason_enum_values_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, PUB_REASON_OK, 0);
    CHECK_EQ_U64(test, PUB_REASON_BAD_ARG, 1);
    CHECK_EQ_U64(test, PUB_REASON_BAD_ACTOR, 2);
    CHECK_EQ_U64(test, PUB_REASON_WORKER_FORBIDDEN, 3);
    CHECK_EQ_U64(test, PUB_REASON_BAD_TRANSITION, 4);
    CHECK_EQ_U64(test, PUB_REASON_UNKNOWN_LOCKED, 5);
    CHECK_EQ_U64(test, PUB_REASON_LIVE_TERMINAL, 6);
    CHECK_EQ_U64(test, PUB_REASON_NOT_RETRYABLE, 7);
    CHECK_EQ_U64(test, PUB_REASON_NOT_CONFIRMED, 8);
    CHECK_EQ_U64(test, PUB_REASON_MANUAL_MODE, 9);
    CHECK_EQ_U64(test, PUB_REASON_NOT_MANUAL, 10);
    CHECK_EQ_U64(test, PUB_REASON_BAD_CHANNEL, 11);
    CHECK_EQ_U64(test, PUB_REASON_CHANNEL_MISMATCH, 12);
    CHECK_EQ_U64(test, PUB_REASON_BAD_KEY, 13);
    CHECK_EQ_U64(test, PUB_REASON_NOT_FOUND, 14);
    CHECK_EQ_U64(test, PUB_REASON_FULL, 15);
    CHECK_EQ_U64(test, PUB_REASON_BAD_FIELD, 16);
    CHECK_EQ_U64(test, PUB_REASON_TOO_LONG, 17);
    CHECK_EQ_U64(test, PUB_REASON_DUPLICATE, 18);
    CHECK_EQ_U64(test, PUB_REASON_BAD_MODE, 19);
    CHECK_EQ_U64(test, PUB_REASON_BAD_ATTEMPT, 20);
    CHECK_EQ_U64(test, PUB_REASON_BAD_POST, 21);
    CHECK_EQ_U64(test, PUB_REASON_BAD_REVISION, 22);
    CHECK_EQ_U64(test, PUB_REASON_COUNT, 23);
}

static void t_pub_rules_reason_texts_pinned_by_value(ctest_t *test) {
    for (uint32_t code = 0u; code < 23u; code++) {
        CHECK_EQ_STR(test, publications_reason_text((publications_reason)code), pub_rules_test_reason_texts[code]);
    }
}

static void t_pub_rules_unknown_reason_codes(ctest_t *test) {
    CHECK_EQ_STR(test, publications_reason_text((publications_reason)23), "unknown publication refusal");
    CHECK_EQ_STR(test, publications_reason_text((publications_reason)99), "unknown publication refusal");
    CHECK_EQ_STR(test, publications_reason_text((publications_reason)255), "unknown publication refusal");
    CHECK_EQ_U64(test, publications_catalog_reason((publications_reason)23), 6);
    CHECK_EQ_U64(test, publications_catalog_reason((publications_reason)99), 6);
    CHECK_EQ_U64(test, publications_catalog_reason((publications_reason)255), 6);
}

static void t_pub_rules_catalog_codes_pinned_by_value(ctest_t *test) {
    for (uint32_t code = 0u; code < 23u; code++) {
        CHECK_EQ_U64(test, publications_catalog_reason((publications_reason)code), pub_rules_test_catalog_codes[code]);
    }
}

CTEST_SUITE("posting_pub_rules",
            {"state_and_actor_constants_pinned", t_pub_rules_state_and_actor_constants_pinned},
            {"reason_enum_values_pinned", t_pub_rules_reason_enum_values_pinned},
            {"reason_texts_pinned_by_value", t_pub_rules_reason_texts_pinned_by_value},
            {"unknown_reason_codes", t_pub_rules_unknown_reason_codes},
            {"catalog_codes_pinned_by_value", t_pub_rules_catalog_codes_pinned_by_value})
