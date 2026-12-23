#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum { STAFF_AT = 1000000 };

static posting_alerts_state staff_state;

static bool staff_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_head head = {.kind = kind, .len = len, .time_us = STAFF_AT};
    return posting_alerts_fold(&staff_state, &head, payload);
}

static void staff_end(uint8_t stopped) {
    const channels_notice_ended ended = {.new_chat_id = -1009876543210, .number = 4u, .http_status = 400u,
                                         .result = CHANNELS_NOTICE_NOT_SENT, .why = CHANNELS_NOTICE_WHY_MOVED, .stopped = stopped};
    (void)staff_fold(CHANNELS_NOTICE_ENDED, &ended, sizeof ended);
}

static const posting_alert_record *staff_record(void) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &staff_state.records[slot];
        if (record->active != 0u && record->kind == POSTING_ALERT_STAFF_BOT) return record;
    }
    return NULL;
}

static void t_staff_bot_that_stopped_is_told_once(ctest_t *test) {
    posting_alerts_init(&staff_state);
    staff_end(0u);
    CHECK_EQ_U64(test, posting_alerts_active(&staff_state), 0u);
    staff_end(1u);
    staff_end(1u);
    CHECK_EQ_U64(test, posting_alerts_active(&staff_state), 1u);
    CHECK(test, staff_record() != NULL && !posting_alerts_has_post(staff_record()));
    CHECK_EQ_U64(test, posting_alerts_unapplied(&staff_state), 0u);
}

static void t_staff_bot_alert_ends_when_an_owner_sets_it(ctest_t *test) {
    const editorial_notices_set set = {.chat_id = -1009876543210, .person = 1u, .daily_min = 600u, .enabled = 1u};
    posting_alerts_init(&staff_state);
    staff_end(1u);
    CHECK(test, staff_fold(EDITORIAL_NOTICES_SET, &set, sizeof set));
    CHECK_EQ_U64(test, posting_alerts_active(&staff_state), 0u);
    staff_end(1u);
    CHECK_EQ_U64(test, posting_alerts_active(&staff_state), 1u);
}

static void t_staff_bot_has_words_of_its_own(ctest_t *test) {
    posting_alert_action action = posting_alerts_action(POSTING_ALERT_STAFF_BOT, 0u, false);
    const char *reason = posting_alerts_reason_text(POSTING_ALERT_STAFF_BOT, CHANNELS_NOTICE_WHY_MOVED);
    CHECK_EQ_STR(test, posting_alerts_kind_name(POSTING_ALERT_STAFF_BOT), "staff_bot");
    CHECK(test, strstr(reason, "staff bot") != NULL && strstr(reason, "Telegram") == NULL);
    CHECK_EQ_STR(test, action.name, "rule_set");
    CHECK(test, strstr(posting_alerts_advice(POSTING_ALERT_STAFF_BOT), "kind=notices") != NULL);
}

static void t_staff_bot_without_a_key_of_its_own_says_so(ctest_t *test) {
    const char *reason = posting_alerts_reason_text(POSTING_ALERT_STAFF_BOT, CHANNELS_NOTICE_WHY_NO_KEY);
    CHECK_EQ_STR(test, reason, "the staff bot is switched off: its key is missing on the server, or it is the key of the bot that posts; "
                               "the staff group needs a bot of its own");
    for (uint8_t why = 0u; why <= CHANNELS_NOTICE_WHY_MAX; why++) {
        const char *words = posting_alerts_reason_text(POSTING_ALERT_STAFF_BOT, why);
        CHECK(test, (strcmp(words, reason) == 0) == (why == CHANNELS_NOTICE_WHY_NO_KEY));
        CHECK(test, strpbrk(words, "0123456789") == NULL);
    }
}

CTEST_SUITE("posting_alerts_staff",
            {"bot_that_stopped_is_told_once", t_staff_bot_that_stopped_is_told_once},
            {"bot_alert_ends_when_an_owner_sets_it", t_staff_bot_alert_ends_when_an_owner_sets_it},
            {"bot_has_words_of_its_own", t_staff_bot_has_words_of_its_own},
            {"bot_without_a_key_of_its_own_says_so", t_staff_bot_without_a_key_of_its_own_says_so})
