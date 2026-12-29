#include "ctest/ctest.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

static void t_a_refused_key_is_named_by_the_answer(ctest_t *test) {
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_KEY_REFUSED, 401u), "the key is wrong or has expired");
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_KEY_REFUSED, 404u), "the key is wrong or has expired");
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_KEY_REFUSED, 0u), "the key is wrong or has expired");
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_KEY_REFUSED, 403u), "no right to post there");
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_KEY_REFUSED, 400u),
                 "the key, the channel's number or the right to post was refused");
}

static void t_the_step_belongs_to_the_word(ctest_t *test) {
    CHECK_EQ_STR(test, posting_halt_step(POSTING_HALT_KEY_REFUSED, 401u), "put the right key in place");
    CHECK_EQ_STR(test, posting_halt_step(POSTING_HALT_KEY_REFUSED, 403u),
                 "give the bot or the account the right to post (on Telegram: make the bot an administrator of the channel)");
    CHECK_EQ_STR(test, posting_halt_step(POSTING_HALT_KEY_REFUSED, 400u),
                 "check the key, the channel's number and the right to post (on Telegram: the bot is an administrator of the channel)");
}

static void t_other_reasons_do_not_look_at_the_answer(ctest_t *test) {
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_NONE, 403u), "none");
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_NOT_CONFIGURED, 403u), "not configured");
    CHECK_EQ_STR(test, posting_halt_word(POSTING_HALT_REPEATED_FAILURE, 400u), "repeated failure");
    CHECK_EQ_STR(test, posting_halt_step(POSTING_HALT_NOT_CONFIGURED, 403u), "put the key in place");
    CHECK_EQ_STR(test, posting_halt_step(POSTING_HALT_REPEATED_FAILURE, 400u), "look at the last failure");
    CHECK_EQ_STR(test, posting_halt_word(4u, 0u), "none");
    CHECK_EQ_STR(test, posting_halt_step(255u, 403u), "");
}

static void t_the_key_of_the_test_bot_is_named(ctest_t *test) {
    static const char named[] = " (this channel posts with the test bot, key TELEGRAM_BOT_TOKEN_TEST)";
    CHECK_EQ_STR(test, posting_halt_bot(POSTING_HALT_NOT_CONFIGURED, true), named);
    CHECK_EQ_STR(test, posting_halt_bot(POSTING_HALT_KEY_REFUSED, true), named);
    CHECK_EQ_STR(test, posting_halt_bot(POSTING_HALT_NOT_CONFIGURED, false), "");
    CHECK_EQ_STR(test, posting_halt_bot(POSTING_HALT_KEY_REFUSED, false), "");
    CHECK_EQ_STR(test, posting_halt_bot(POSTING_HALT_REPEATED_FAILURE, true), "");
    CHECK_EQ_STR(test, posting_halt_bot(POSTING_HALT_NONE, true), "");
}

static void t_what_follows_the_key_looks_at_the_switch(ctest_t *test) {
    static const uint8_t reasons[] = {POSTING_HALT_NO_RIGHT_TO_KEY, POSTING_HALT_NOT_IN_STORE};
    for (uint32_t index = 0; index < sizeof reasons; index++) {
        CHECK(test, posting_halt_next_of(reasons[index], true) == POSTING_HALT_NEXT_GOES_ON);
        CHECK(test, posting_halt_next_of(reasons[index], false) == POSTING_HALT_NEXT_STAYS_OFF);
    }
    for (uint8_t reason = POSTING_HALT_NONE; reason <= POSTING_HALT_REPEATED_FAILURE; reason++) {
        CHECK(test, posting_halt_next_of(reason, true) == POSTING_HALT_NEXT_PERSON && posting_halt_next_of(reason, false) == POSTING_HALT_NEXT_PERSON);
    }
    CHECK_EQ_STR(test, posting_halt_next_words(POSTING_HALT_NEXT_GOES_ON), "; then the channel goes on by itself");
    CHECK_EQ_STR(test, posting_halt_next_words(POSTING_HALT_NEXT_STAYS_OFF), "; the channel stays off until a person switches it on");
    CHECK_EQ_STR(test, posting_halt_next_words(POSTING_HALT_NEXT_PERSON), ", then switch the channel on again");
}

CTEST_SUITE("posting_halt",
            {"what_follows_the_key_looks_at_the_switch", t_what_follows_the_key_looks_at_the_switch},
            {"the_key_of_the_test_bot_is_named", t_the_key_of_the_test_bot_is_named},
            {"a_refused_key_is_named_by_the_answer", t_a_refused_key_is_named_by_the_answer},
            {"the_step_belongs_to_the_word", t_the_step_belongs_to_the_word},
            {"other_reasons_do_not_look_at_the_answer", t_other_reasons_do_not_look_at_the_answer})
