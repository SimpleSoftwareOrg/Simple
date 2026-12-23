#include "ctest/ctest.h"
#include "systems/posting/shared/posting_renew/posting_renew.h"

static void t_posting_renew_the_answer_names_what_is_wrong(ctest_t *test) {
    CHECK_EQ_U64(test, posting_renew_reason(true, 0u), 1);
    CHECK_EQ_U64(test, posting_renew_reason(true, 400u), 1);
    CHECK_EQ_U64(test, posting_renew_reason(false, 401u), 2);
    CHECK_EQ_U64(test, posting_renew_reason(false, 400u), 3);
    CHECK_EQ_U64(test, posting_renew_reason(false, 403u), 3);
    CHECK_EQ_U64(test, posting_renew_reason(false, 200u), 0);
    CHECK_EQ_U64(test, posting_renew_reason(false, 0u), 0);
    CHECK_EQ_U64(test, posting_renew_reason(false, 404u), 0);
}

static void t_posting_renew_words_and_steps(ctest_t *test) {
    CHECK_EQ_STR(test, posting_renew_word(0u), "the platform gave no access token");
    CHECK_EQ_STR(test, posting_renew_word(1u), "a key is missing: the client id, the client secret or the refresh token");
    CHECK_EQ_STR(test, posting_renew_word(2u),
                 "the client id or the client secret was refused, or the refresh token belongs to another client id");
    CHECK_EQ_STR(test, posting_renew_word(3u), "the refresh token was refused: it has run out or was taken back");
    CHECK_EQ_STR(test, posting_renew_step(0u), "check the client id, the client secret and the refresh token");
    CHECK_EQ_STR(test, posting_renew_step(1u), "put the client id, the client secret and the refresh token in place");
    CHECK_EQ_STR(test, posting_renew_step(2u),
                 "put the client id, the client secret and the refresh token of one sign-in in place");
    CHECK_EQ_STR(test, posting_renew_step(3u), "sign in at the platform again and put the new refresh token in place");
}

static void t_posting_renew_unknown_reason_has_words(ctest_t *test) {
    CHECK_EQ_STR(test, posting_renew_word(4u), "the platform gave no access token");
    CHECK_EQ_STR(test, posting_renew_step(255u), "check the client id, the client secret and the refresh token");
}

CTEST_SUITE("posting_renew",
            {"the_answer_names_what_is_wrong", t_posting_renew_the_answer_names_what_is_wrong},
            {"words_and_steps", t_posting_renew_words_and_steps},
            {"unknown_reason_has_words", t_posting_renew_unknown_reason_has_words})
