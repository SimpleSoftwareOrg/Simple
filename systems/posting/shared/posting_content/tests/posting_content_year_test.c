#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    PC_YEAR_EVENTS = 312,
    PC_YEAR_STEP_S = 28 * 3600,
    PC_YEAR_LEAD_S = 29 * 86400,
    PC_YEAR_OPEN = 24,
    PC_YEAR_FREED = PC_YEAR_EVENTS - POSTING_EVENT_BOOK_ROWS
};

static const int64_t PC_YEAR_START_S = 1800000000;

static posting_content_state pc_year_state;
static posting_content_state pc_year_other;
static posting_content_view pc_year_view;
static unsigned char pc_year_room[sizeof(editorial_post_drafted) + 7];
static int64_t pc_year_now_us;

static void pc_year_fold(uint16_t kind, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = pc_year_now_us};
    const ev_selector *selector = &posting_content_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&pc_year_state, &head, payload);
    }
}

static void pc_year_id(uint8_t out[16], uint8_t tag, uint32_t number) {
    uint8_t bytes[4];
    memcpy(bytes, &number, sizeof bytes);
    memset(out, 0, 16);
    out[0] = tag;
    out[14] = bytes[1];
    out[15] = bytes[0];
}

static int64_t pc_year_start(uint32_t number) {
    return PC_YEAR_START_S + PC_YEAR_LEAD_S + (int64_t)number * PC_YEAR_STEP_S;
}

static void pc_year_announce(uint32_t number) {
    calendar_event_set event = {.start_utc = pc_year_start(number), .brand = 1, .status = 1};
    editorial_post_drafted draft = {.revision = 1, .text_bytes = 7, .channel = 1, .brand = 1, .lang = {'e', 'n'},
                                    .origin = 1};
    event.end_utc = event.start_utc + 7200;
    pc_year_now_us = (event.start_utc - PC_YEAR_LEAD_S) * 1000000;
    pc_year_id(event.event_id, 0xE1u, number);
    pc_year_fold(POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    pc_year_id(draft.event_id, 0xE1u, number);
    pc_year_id(draft.post_id, 0xA1u, number);
    memcpy(pc_year_room, &draft, sizeof draft);
    memcpy(pc_year_room + sizeof draft, "Evening", 7);
    pc_year_fold(EDITORIAL_POST_DRAFTED, pc_year_room, sizeof pc_year_room);
}

static void pc_year_publish(uint32_t number) {
    editorial_post_scheduled scheduled = {.revision = 1, .channel = 1};
    editorial_pub_due due = {.revision = 1, .channel = 1, .mode = 1};
    editorial_pub_live live = {.channel = 1, .actor = 1};
    pc_year_id(scheduled.post_id, 0xA1u, number);
    pc_year_id(due.post_id, 0xA1u, number);
    pc_year_id(due.pub_id, 0xB1u, number);
    pc_year_id(live.pub_id, 0xB1u, number);
    pc_year_fold(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled);
    pc_year_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    pc_year_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static bool pc_year_look(uint32_t number) {
    uint8_t pub_id[16];
    pc_year_id(pub_id, 0xB1u, number);
    return posting_content_lookup(&pc_year_state, pub_id, &pc_year_view);
}

static bool pc_year_holds(uint32_t number) {
    uint8_t event_id[16];
    pc_year_id(event_id, 0xE1u, number);
    for (uint32_t index = 0; index < POSTING_EVENT_BOOK_ROWS; index++) {
        if (memcmp(pc_year_state.events[index].event_id, event_id, 16) == 0) return true;
    }
    return false;
}

static uint32_t pc_year_upcoming_held(uint32_t newest) {
    uint32_t held = 0;
    uint32_t oldest = newest > PC_YEAR_OPEN ? newest - PC_YEAR_OPEN : 1;
    for (uint32_t number = oldest; number <= newest; number++) {
        if (pc_year_holds(number)) held += 1u;
    }
    return held;
}

static void pc_year_run(ctest_t *test) {
    memset(&pc_year_state, 0, sizeof pc_year_state);
    for (uint32_t number = 1; number <= PC_YEAR_EVENTS; number++) {
        pc_year_announce(number);
        CHECK_EQ_U64(test, pc_year_upcoming_held(number), number > 24 ? 25 : number);
        if (number <= PC_YEAR_OPEN) continue;
        pc_year_publish(number - PC_YEAR_OPEN);
        CHECK(test, pc_year_look(number - PC_YEAR_OPEN));
        CHECK_EQ_I64(test, pc_year_view.event_start_utc, pc_year_start(number - PC_YEAR_OPEN));
    }
    CHECK_EQ_U64(test, pc_year_state.events_dropped, 0);
    CHECK_EQ_U64(test, pc_year_state.posts_dropped, 0);
    CHECK_EQ_U64(test, pc_year_state.unapplied, 0);
}

static void t_pc_year_keeps_every_upcoming_event(ctest_t *test) {
    pc_year_run(test);
    pc_year_other = pc_year_state;
    pc_year_run(test);
    CHECK_EQ_I64(test, memcmp(&pc_year_state, &pc_year_other, sizeof pc_year_state), 0);
}

static void t_pc_year_post_of_a_freed_event_shows_text_without_event(ctest_t *test) {
    pc_year_run(test);
    CHECK(test, !pc_year_holds(PC_YEAR_FREED));
    CHECK(test, pc_year_look(PC_YEAR_FREED));
    CHECK_EQ_U64(test, pc_year_view.has_event, 0);
    CHECK_EQ_U64(test, pc_year_view.has_event_time, 0);
    CHECK_EQ_U64(test, pc_year_view.event_title.len, 0);
    CHECK_EQ_MEM(test, pc_year_view.text.ptr, pc_year_view.text.len, "Evening", 7);
    CHECK_EQ_U64(test, pc_year_view.pub_state, EDITORIAL_PUB_LIVE_STATE);
}

CTEST_SUITE("posting_content_year",
            {"keeps_every_upcoming_event", t_pc_year_keeps_every_upcoming_event},
            {"post_of_a_freed_event_shows_text_without_event",
             t_pc_year_post_of_a_freed_event_shows_text_without_event})
