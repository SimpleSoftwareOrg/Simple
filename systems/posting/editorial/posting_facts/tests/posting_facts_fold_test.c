#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"

static void facts_test_fold(posting_facts_state *state, const mail_waiting_for_posting *event) {
    _Alignas(8) unsigned char payload[sizeof *event];
    ev_head head = {0};
    memcpy(payload, event, sizeof payload);
    posting_facts_module.selectors[0].folds[0].fold(state, &head, payload);
}

static void t_the_last_summary_is_kept(ctest_t *test) {
    posting_facts_state state = {0};
    mail_waiting_for_posting first = {.oldest_received_utc = 100, .waiting_count = 7u, .replies_pending_count = 3u};
    mail_waiting_for_posting second = {.oldest_received_utc = 200, .waiting_count = MAIL_WAITING_MESSAGES_MAX,
                                       .replies_pending_count = MAIL_WAITING_REPLIES_MAX};
    facts_test_fold(&state, &first);
    CHECK_EQ_MEM(test, &state.summary, sizeof state.summary, &first, sizeof first);
    facts_test_fold(&state, &second);
    CHECK_EQ_MEM(test, &state.summary, sizeof state.summary, &second, sizeof second);
}

static void t_a_summary_over_a_limit_is_ignored(ctest_t *test) {
    posting_facts_state state = {0};
    mail_waiting_for_posting good = {.oldest_received_utc = 100, .waiting_count = 1u, .replies_pending_count = 1u};
    mail_waiting_for_posting many = {.oldest_received_utc = 200, .waiting_count = MAIL_WAITING_MESSAGES_MAX + 1u};
    mail_waiting_for_posting replies = {.oldest_received_utc = 300, .replies_pending_count = MAIL_WAITING_REPLIES_MAX + 1u};
    facts_test_fold(&state, &good);
    facts_test_fold(&state, &many);
    CHECK_EQ_MEM(test, &state.summary, sizeof state.summary, &good, sizeof good);
    facts_test_fold(&state, &replies);
    CHECK_EQ_MEM(test, &state.summary, sizeof state.summary, &good, sizeof good);
}

static void t_the_selector_keeps_its_name_and_size(ctest_t *test) {
    CHECK_EQ_U64(test, posting_facts_module.selector_count, 1u);
    CHECK_EQ_STR(test, posting_facts_module.selectors[0].name, "editorial.posting_view_messages");
    CHECK_EQ_U64(test, posting_facts_module.selectors[0].bytes, 16u);
    CHECK_EQ_U64(test, posting_facts_module.handler_count, 0u);
}

CTEST_SUITE("posting_facts_fold",
            {"the_last_summary_is_kept", t_the_last_summary_is_kept},
            {"a_summary_over_a_limit_is_ignored", t_a_summary_over_a_limit_is_ignored},
            {"the_selector_keeps_its_name_and_size", t_the_selector_keeps_its_name_and_size})
