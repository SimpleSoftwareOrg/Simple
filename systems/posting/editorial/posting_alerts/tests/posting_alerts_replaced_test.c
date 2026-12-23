#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"

enum { REPLACED_ALERT_CHANNEL = 2, REPLACED_ALERT_GONE = 5 };

static posting_alerts_state replaced_alert_state;

static void replaced_alert_fold(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    ev_head head = {.kind = kind, .len = len, .time_us = 1000000000};
    CHECK(test, posting_alerts_fold(&replaced_alert_state, &head, payload));
}

static uint32_t replaced_alert_open_after(ctest_t *test, uint8_t reason) {
    editorial_pub_due due = {.channel = REPLACED_ALERT_CHANNEL, .mode = 1u, .revision = 1u};
    channels_alert gone = {.channel = REPLACED_ALERT_CHANNEL, .reason = REPLACED_ALERT_GONE};
    editorial_pub_follow_closed closed = {.channel = REPLACED_ALERT_CHANNEL, .reason = reason};
    posting_alerts_init(&replaced_alert_state);
    due.pub_id[0] = 0x30u;
    due.post_id[0] = 0x10u;
    memcpy(gone.pub_id, due.pub_id, sizeof gone.pub_id);
    memcpy(closed.pub_id, due.pub_id, sizeof closed.pub_id);
    memcpy(closed.post_id, due.post_id, sizeof closed.post_id);
    replaced_alert_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    replaced_alert_fold(test, CHANNELS_ALERT, sizeof gone, &gone);
    CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 1);
    replaced_alert_fold(test, EDITORIAL_PUB_FOLLOW_CLOSED, sizeof closed, &closed);
    return posting_alerts_active(&replaced_alert_state);
}

static void t_replaced_alert_closes_when_a_newer_version_took_its_place(ctest_t *test) {
    CHECK_EQ_U64(test, replaced_alert_open_after(test, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED), 0);
}

static void t_replaced_alert_stays_when_nothing_took_its_place(ctest_t *test) {
    CHECK_EQ_U64(test, replaced_alert_open_after(test, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN), 1);
}

static void t_replaced_alert_of_a_lost_answer_closes_when_its_message_is_gone(ctest_t *test) {
    editorial_pub_follow_closed closed = {.channel = REPLACED_ALERT_CHANNEL, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN, .pub_id = {0x30u},
                                          .post_id = {0x10u}};
    editorial_pub_waits_person wait = {.reason = EDITORIAL_WAIT_UNKNOWN, .channel = REPLACED_ALERT_CHANNEL, .pub_id = {0x31u}};
    posting_alerts_init(&replaced_alert_state);
    replaced_alert_fold(test, EDITORIAL_PUB_WAITS_PERSON, sizeof wait, &wait);
    wait.pub_id[0] = closed.pub_id[0];
    replaced_alert_fold(test, EDITORIAL_PUB_WAITS_PERSON, sizeof wait, &wait);
    CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 2);
    replaced_alert_fold(test, EDITORIAL_PUB_FOLLOW_CLOSED, sizeof closed, &closed);
    CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 1);
}

static uint32_t replaced_attention_after(ctest_t *test, uint8_t attention, uint8_t reason) {
    editorial_pub_due due = {.channel = REPLACED_ALERT_CHANNEL, .mode = 1u, .revision = 1u};
    editorial_pub_attention asked = {.revision = 1u, .channel = REPLACED_ALERT_CHANNEL, .reason = attention};
    editorial_pub_follow_closed closed = {.channel = REPLACED_ALERT_CHANNEL, .reason = reason};
    posting_alerts_init(&replaced_alert_state);
    due.pub_id[0] = 0x30u;
    due.post_id[0] = 0x10u;
    memcpy(asked.pub_id, due.pub_id, sizeof asked.pub_id);
    memcpy(asked.post_id, due.post_id, sizeof asked.post_id);
    memcpy(closed.pub_id, due.pub_id, sizeof closed.pub_id);
    memcpy(closed.post_id, due.post_id, sizeof closed.post_id);
    replaced_alert_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    replaced_alert_fold(test, EDITORIAL_PUB_ATTENTION_NEEDED, sizeof asked, &asked);
    CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 1);
    replaced_alert_fold(test, EDITORIAL_PUB_FOLLOW_CLOSED, sizeof closed, &closed);
    return posting_alerts_active(&replaced_alert_state);
}

static void t_replaced_text_that_fits_closes_only_its_question(ctest_t *test) {
    CHECK_EQ_U64(test, replaced_attention_after(test, EDITORIAL_ATTENTION_EVENT_CHANGED, EDITORIAL_FOLLOW_CLOSED_TEXT_FITS), 0);
    CHECK_EQ_U64(test, replaced_attention_after(test, EDITORIAL_ATTENTION_EVENT_HIDDEN, EDITORIAL_FOLLOW_CLOSED_TEXT_FITS), 1);
    CHECK_EQ_U64(test, replaced_alert_open_after(test, EDITORIAL_FOLLOW_CLOSED_TEXT_FITS), 1);
}

static void replaced_alert_possible(ctest_t *test) {
    editorial_pub_due due = {.pub_id = {0x30u}, .post_id = {0x10u}, .channel = REPLACED_ALERT_CHANNEL, .mode = 1u, .revision = 1u};
    editorial_pub_follow_alert alert = {.pub_id = {0x30u}, .post_id = {0x10u}, .channel = REPLACED_ALERT_CHANNEL,
                                        .reason = EDITORIAL_FOLLOW_ALERT_POSSIBLE};
    posting_alerts_init(&replaced_alert_state);
    replaced_alert_fold(test, EDITORIAL_PUB_DUE, sizeof due, &due);
    replaced_alert_fold(test, EDITORIAL_PUB_FOLLOW_ALERT, sizeof alert, &alert);
    CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 1);
}

static void t_replaced_alert_of_a_match_ends_on_a_persons_word_only(ctest_t *test) {
    static const uint8_t actors[] = {EDITORIAL_PUB_ACTOR_SYSTEM, EDITORIAL_PUB_ACTOR_PERSON};
    for (uint32_t index = 0; index < sizeof actors; index++) {
        struct {
            editorial_pub_live fact;
            char number[2];
        } live = {.fact = {.pub_id = {0x30u}, .live_utc = 1000, .remote_id_bytes = 2u, .channel = REPLACED_ALERT_CHANNEL}, .number = "42"};
        live.fact.actor = actors[index];
        replaced_alert_possible(test);
        replaced_alert_fold(test, EDITORIAL_PUB_LIVE, EDITORIAL_PUB_LIVE_BYTES + 2u, &live);
        CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 1u - index);
    }
}

static void t_replaced_alert_of_a_refused_match_leaves_none(ctest_t *test) {
    const editorial_pub_follow_closed closed = {.pub_id = {0x30u}, .post_id = {0x10u}, .channel = REPLACED_ALERT_CHANNEL,
                                                .reason = EDITORIAL_FOLLOW_CLOSED_NOT_THIS};
    replaced_alert_possible(test);
    replaced_alert_fold(test, EDITORIAL_PUB_FOLLOW_CLOSED, sizeof closed, &closed);
    CHECK_EQ_U64(test, posting_alerts_active(&replaced_alert_state), 0);
}

CTEST_SUITE("posting_alerts_replaced",
            {"closes_when_a_newer_version_took_its_place", t_replaced_alert_closes_when_a_newer_version_took_its_place},
            {"of_a_match_ends_on_a_persons_word_only", t_replaced_alert_of_a_match_ends_on_a_persons_word_only},
            {"of_a_refused_match_leaves_none", t_replaced_alert_of_a_refused_match_leaves_none},
            {"stays_when_nothing_took_its_place", t_replaced_alert_stays_when_nothing_took_its_place},
            {"of_a_lost_answer_closes_when_its_message_is_gone", t_replaced_alert_of_a_lost_answer_closes_when_its_message_is_gone},
            {"text_that_fits_closes_only_its_question", t_replaced_text_that_fits_closes_only_its_question})
