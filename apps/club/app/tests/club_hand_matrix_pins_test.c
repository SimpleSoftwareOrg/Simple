#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_hand_matrix.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/publications/publications.h"

static hand_matrix_world pins_world;
static hand_matrix_snap pins_snap;

static bool pins_open(hand_matrix_wait wait_kind, hand_matrix_way way, hand_matrix_back back_when) {
    hand_matrix_cell cell = {
        .wait_kind = wait_kind,
        .first_way = way,
        .back_when = back_when
    };
    return hand_matrix_prepare(&cell, &pins_world);
}

static void pins_advance_raw(int64_t target_utc) {
    int64_t now_utc = club_life_wall();
    if (target_utc > now_utc) hostsim_advance(&club_sim_host, (uint64_t)(target_utc - now_utc) * 1000u);
}

static bool pins_push_mode(uint8_t mode) {
    static const char name[] = "telegram_test";
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + sizeof name];
    editorial_channel_set event = {
        .channel = HAND_MATRIX_CHANNEL,
        .mode = mode,
        .enabled = 1u,
        .lang_count = 1u,
        .name_bytes = (uint8_t)(sizeof name - 1u)
    };
    evhost_input input = {
        .system = CLUB_POSTING,
        .kind = EDITORIAL_CHANNEL_SET,
        .len = (uint32_t)(sizeof event + sizeof name - 1u),
        .payload = room
    };
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, name, sizeof name - 1u);
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK &&
           hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool pins_read_hex(const char *hex, uint8_t out[EDITORIAL_ID_BYTES]) {
    for (uint32_t index = 0u; index < EDITORIAL_ID_BYTES; index++) {
        unsigned value = 0u;
        if (sscanf(hex + 2u * index, "%2x", &value) != 1) return false;
        out[index] = (uint8_t)value;
    }
    return true;
}

static void hand_matrix_pins_handed_over_words(ctest_t *test) {
    uint32_t bytes = 0u;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posting_content_state *content;
    const publications_book *pubs;
    const posting_alerts_state *alerts;
    const pub_follow_state *follow;
    goes_out_facts facts;
    goes_out_plan plan;
    CHECK(test, pins_open(HAND_WAIT_DUE_429, HAND_WAY_MANUAL, HAND_BACK_BEFORE_TICK));
    CHECK(test, pins_push_mode(2u) && pins_push_mode(1u));
    content = hostsim_state(&club_sim_host, CLUB_POSTING, "posting.content", &bytes);
    pubs = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.publications", &bytes);
    alerts = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.posting_alerts", &bytes);
    follow = hostsim_state(&club_sim_host, CLUB_POSTING, "editorial.pub_follow", &bytes);
    CHECK(test, content != NULL && pubs != NULL && pins_read_hex(pins_world.post_hex, post_id));
    facts = (goes_out_facts){.content = content, .held = {.alerts = alerts, .follow = follow, .channels = pubs->channels, .now_utc = club_life_wall()}};
    plan = (goes_out_plan){.post_id = post_id, .due_utc = pins_world.due_utc, .channel = HAND_MATRIX_CHANNEL};
    CHECK_EQ_I64(test, (int64_t)goes_out_as_things_stand(&facts, &plan), (int64_t)GOES_OUT_HANDED_OVER);
}

static void hand_matrix_pins_queue_marks_at_switch(ctest_t *test) {
    CHECK(test, pins_open(HAND_WAIT_DUE_429, HAND_WAY_MANUAL, HAND_BACK_BEFORE_TICK));
    CHECK(test, pins_push_mode(2u) && pins_push_mode(1u));
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, hand_matrix_pass(HAND_MATRIX_HOUR_S));
    CHECK(test, hand_matrix_read_snap(&pins_world, &pins_snap));
    CHECK_EQ_U64(test, pins_snap.online_count, 0u);
    CHECK(test, strstr(pins_snap.alerts_raw, "this channel was set to be worked by hand") != NULL);
}

static void hand_matrix_pins_correction_held_back_alert(ctest_t *test) {
    CHECK(test, pins_open(HAND_WAIT_EDIT_429, HAND_WAY_MANUAL, HAND_BACK_BEFORE_TICK));
    CHECK(test, pins_push_mode(2u) && pins_push_mode(1u));
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, hand_matrix_pass(HAND_MATRIX_SETTLE_S));
    CHECK(test, hand_matrix_read_snap(&pins_world, &pins_snap));
    CHECK(test, strstr(pins_snap.alerts_raw, "alert kind=held_back ") != NULL);
}

static void hand_matrix_pins_schedule_keeps_due_back(ctest_t *test) {
    CHECK(test, pins_open(HAND_WAIT_PLANNED_HAND, HAND_WAY_MANUAL, HAND_BACK_INSIDE_LATE));
    pins_advance_raw(pins_world.due_utc + 60);
    CHECK(test, pins_push_mode(1u));
    CHECK(test, hand_matrix_pass(HAND_MATRIX_HOUR_S));
    CHECK(test, hand_matrix_read_snap(&pins_world, &pins_snap));
    CHECK_EQ_U64(test, pins_snap.online_count, 0u);
    CHECK(test, strstr(pins_snap.alerts_raw, "its time came while the channel was worked by hand") != NULL);
}

CTEST_SUITE("club_hand_matrix_pins",
            {"handed_over_words", hand_matrix_pins_handed_over_words},
            {"queue_marks_at_switch", hand_matrix_pins_queue_marks_at_switch},
            {"correction_held_back_alert", hand_matrix_pins_correction_held_back_alert},
            {"schedule_keeps_due_back", hand_matrix_pins_schedule_keeps_due_back})
