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

CTEST_SUITE("posting_alerts_replaced",
            {"closes_when_a_newer_version_took_its_place", t_replaced_alert_closes_when_a_newer_version_took_its_place},
            {"stays_when_nothing_took_its_place", t_replaced_alert_stays_when_nothing_took_its_place})
