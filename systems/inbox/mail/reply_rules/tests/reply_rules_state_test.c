#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static const uint8_t reply_rules_state_move_expected[8][8] = {
    {0, 1, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 0, 0, 0, 0, 1},
    {0, 1, 0, 1, 0, 0, 0, 1},
    {0, 1, 0, 0, 1, 1, 1, 1},
    {0, 0, 0, 0, 0, 0, 0, 0},
    {0, 1, 1, 0, 0, 0, 0, 1},
    {0, 0, 0, 0, 1, 1, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0},
};

static const uint8_t reply_rules_state_open_expected[8] = {0, 1, 1, 1, 0, 1, 1, 0};
static const uint8_t reply_rules_state_closed_expected[8] = {0, 0, 0, 0, 1, 0, 0, 1};

static const char *const reply_rules_state_reason_expected[18] = {
    "ok",
    "The replies table has 256 open replies and cannot accept another draft.",
    "The reply id does not exist in the replies state.",
    "The thread id has no recorded inbound message and recipient mark.",
    "The request carries an invalid field value or non-zero reserved bytes.",
    "The hash field is all zeroes or malformed.",
    "The channel number is outside 1 to 16.",
    "The author kind must be person or model.",
    "A person identifier greater than zero is required for this action.",
    "The reply cannot make that state transition from its current state.",
    "The approved hash or revision does not match the current draft.",
    "A person rewrite must change the text hash; disclosure stays set on model drafts.",
    "The channel answer window for this thread has already closed.",
    "Another reply for this thread is already ready and in flight.",
    "A reply with unknown outcome cannot be made ready until a person resolves it.",
    "The answer window exceeds the allowed maximum of 31536000 seconds.",
    "A reply with this thread and nonce already exists.",
    "The far-side answer window for this record has already closed.",
};

static void t_reply_rules_state_move_table_every_pair(ctest_t *test) {
    for (uint8_t from_state = 0; from_state < 8; from_state++) {
        for (uint8_t to_state = 0; to_state < 8; to_state++) {
            uint32_t expected = reply_rules_state_move_expected[from_state][to_state];
            CHECK_EQ_U64(test, mail_replies_can_move(from_state, to_state), expected);
        }
    }
    CHECK_EQ_U64(test, mail_replies_can_move(8, 1), 0);
    CHECK_EQ_U64(test, mail_replies_can_move(1, 8), 0);
    CHECK_EQ_U64(test, mail_replies_can_move(255, 255), 0);
}

static void t_reply_rules_state_all_zero_edges(ctest_t *test) {
    uint8_t zeros[4] = {0, 0, 0, 0};
    uint8_t first_set[4] = {1, 0, 0, 0};
    uint8_t last_set[4] = {0, 0, 0, 1};
    CHECK(test, mail_reply_all_zero(NULL, 4));
    CHECK(test, mail_reply_all_zero(zeros, 0));
    CHECK(test, mail_reply_all_zero(zeros, 4));
    CHECK(test, !mail_reply_all_zero(first_set, 4));
    CHECK(test, !mail_reply_all_zero(last_set, 4));
    CHECK(test, mail_reply_all_zero(first_set, 0));
}

static void t_reply_rules_state_valid_channel_edges(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_valid_channel(0), 0);
    CHECK_EQ_U64(test, mail_reply_valid_channel(1), 1);
    CHECK_EQ_U64(test, mail_reply_valid_channel(16), 1);
    CHECK_EQ_U64(test, mail_reply_valid_channel(17), 0);
    CHECK_EQ_U64(test, mail_reply_valid_channel(255), 0);
}

static void t_reply_rules_state_valid_author_edges(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_valid_author(1, 0), 0);
    CHECK_EQ_U64(test, mail_reply_valid_author(1, 1), 1);
    CHECK_EQ_U64(test, mail_reply_valid_author(1, 4000000), 1);
    CHECK_EQ_U64(test, mail_reply_valid_author(2, 0), 1);
    CHECK_EQ_U64(test, mail_reply_valid_author(2, 1), 0);
    CHECK_EQ_U64(test, mail_reply_valid_author(0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_valid_author(3, 0), 0);
}

static void t_reply_rules_state_valid_retention_edges(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_valid_retention(0), 0);
    CHECK_EQ_U64(test, mail_reply_valid_retention(1), 1);
    CHECK_EQ_U64(test, mail_reply_valid_retention(365), 1);
    CHECK_EQ_U64(test, mail_reply_valid_retention(366), 0);
    CHECK_EQ_U64(test, mail_reply_valid_retention(65535), 0);
}

static void t_reply_rules_state_open_closed_every_state(ctest_t *test) {
    for (uint8_t state = 0; state < 8; state++) {
        CHECK_EQ_U64(test, mail_reply_is_open_state(state), reply_rules_state_open_expected[state]);
        CHECK_EQ_U64(test, mail_reply_is_closed_state(state), reply_rules_state_closed_expected[state]);
    }
    CHECK_EQ_U64(test, mail_reply_is_open_state(8), 0);
    CHECK_EQ_U64(test, mail_reply_is_closed_state(255), 0);
}

static void t_reply_rules_state_reason_texts_exact(ctest_t *test) {
    for (uint32_t reason = 0; reason < 18; reason++) {
        CHECK_EQ_STR(test, mail_replies_reason_text((uint8_t)reason), reply_rules_state_reason_expected[reason]);
    }
    CHECK_EQ_STR(test, mail_replies_reason_text(18), "Unknown reply rejection reason.");
    CHECK_EQ_STR(test, mail_replies_reason_text(255), "Unknown reply rejection reason.");
}

CTEST_SUITE("reply_rules_state",
            {"move_table_every_pair", t_reply_rules_state_move_table_every_pair},
            {"all_zero_edges", t_reply_rules_state_all_zero_edges},
            {"valid_channel_edges", t_reply_rules_state_valid_channel_edges},
            {"valid_author_edges", t_reply_rules_state_valid_author_edges},
            {"valid_retention_edges", t_reply_rules_state_valid_retention_edges},
            {"open_closed_every_state", t_reply_rules_state_open_closed_every_state},
            {"reason_texts_exact", t_reply_rules_state_reason_texts_exact})
