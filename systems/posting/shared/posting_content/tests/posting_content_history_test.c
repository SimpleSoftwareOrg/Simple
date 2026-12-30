#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_event_times/tests/posting_history_kit.h"

enum {
    PC_HISTORY_SEEDS = 30,
    PC_HISTORY_FACTS = 1500,
    PC_HISTORY_NOW_S = 1800000000,
    PC_HISTORY_LIVE = POSTING_EVENT_BOOK_ROWS - 4,
    PC_HISTORY_DATED = PC_HISTORY_LIVE - 20
};

static posting_content_state pc_history_state;
static uint64_t pc_history_source;

static void pc_history_fold(const ev_head *head, const unsigned char *payload) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == head->kind) selector->folds[index].fold(&pc_history_state, head, payload);
    }
}

static const posting_content_event *pc_history_find(const uint8_t event_id[16]) {
    for (uint32_t index = 0; index < POSTING_EVENT_BOOK_ROWS; index++) {
        const posting_content_event *event = &pc_history_state.events[index];
        if (event->used != 0 && memcmp(event->event_id, event_id, 16) == 0) return event;
    }
    return NULL;
}

static void pc_history_check_texts(ctest_t *test, const posting_content_event *held, uint32_t event) {
    uint32_t name = history_kit_stamp(event, POSTING_EVENT_NAME);
    uint32_t content = history_kit_stamp(event, POSTING_EVENT_CONTENT);
    char text[HISTORY_KIT_STAMP_BYTES];
    CHECK_EQ_U64(test, held->has_name, name != 0);
    CHECK_EQ_U64(test, held->name_len, name != 0 ? 8 : 0);
    CHECK_EQ_U64(test, held->has_content, content != 0);
    CHECK_EQ_U64(test, held->djs_bytes, content != 0 ? 8 : 0);
    history_kit_text(text, name);
    if (name != 0) CHECK_EQ_MEM(test, held->name, 8, text, 8);
    history_kit_text(text, content);
    if (content != 0) CHECK_EQ_MEM(test, held->djs, 8, text, 8);
}

static void pc_history_check_slug(ctest_t *test, const posting_content_event *held, uint32_t event) {
    uint32_t slug = history_kit_stamp(event, POSTING_EVENT_SLUG);
    char text[HISTORY_KIT_STAMP_BYTES];
    CHECK_EQ_U64(test, held->slug_len, slug != 0 ? 8 : 0);
    history_kit_text(text, slug);
    if (slug != 0) CHECK_EQ_MEM(test, held->slug, 8, text, 8);
}

static void pc_history_check_rows(ctest_t *test, const posting_content_event *held, uint32_t event) {
    uint32_t core = history_kit_stamp(event, POSTING_EVENT_CORE);
    uint32_t tickets = history_kit_stamp(event, POSTING_EVENT_TICKETS);
    uint32_t images = history_kit_stamp(event, POSTING_EVENT_IMAGES);
    char text[HISTORY_KIT_STAMP_BYTES];
    CHECK_EQ_U64(test, held->has_core, core != 0);
    CHECK_EQ_I64(test, held->start_utc, core != 0 ? history_kit_start_utc(core) : 0);
    CHECK_EQ_U64(test, held->has_tickets, tickets != 0);
    CHECK_EQ_U64(test, held->tickets_count, tickets != 0);
    CHECK_EQ_I64(test, held->tickets[0].price, tickets);
    CHECK_EQ_U64(test, held->has_images, images != 0);
    CHECK_EQ_U64(test, held->images_count, images != 0);
    history_kit_text(text, images);
    if (images != 0) CHECK_EQ_MEM(test, held->images[0].url + 24, 8, text, 8);
}

static uint32_t pc_history_known(uint32_t event) {
    uint32_t known = history_kit_stamp(event, POSTING_EVENT_CORE) | history_kit_stamp(event, POSTING_EVENT_NAME);
    known |= history_kit_stamp(event, POSTING_EVENT_CONTENT) | history_kit_stamp(event, POSTING_EVENT_TICKETS);
    known |= history_kit_stamp(event, POSTING_EVENT_SLUG);
    return known | history_kit_stamp(event, POSTING_EVENT_IMAGES);
}

static void pc_history_check(ctest_t *test, uint32_t event) {
    uint8_t event_id[16];
    const posting_content_event *held;
    history_kit_id(event_id, event);
    held = pc_history_find(event_id);
    CHECK_EQ_U64(test, held != NULL, pc_history_known(event) != 0);
    if (held == NULL) return;
    pc_history_check_texts(test, held, event);
    pc_history_check_slug(test, held, event);
    pc_history_check_rows(test, held, event);
}

static void t_pc_history_random_facts_end_as_the_highest_number_model(ctest_t *test) {
    for (uint64_t seed = 1; seed <= PC_HISTORY_SEEDS; seed++) {
        memset(&pc_history_state, 0, sizeof pc_history_state);
        history_kit_start(seed);
        for (uint32_t count = 0; count < PC_HISTORY_FACTS; count++) {
            const history_kit_fact *fact = history_kit_next();
            pc_history_fold(&fact->head, fact->payload);
        }
        for (uint32_t event = 0; event < HISTORY_KIT_EVENTS; event++) pc_history_check(test, event);
        CHECK_EQ_U64(test, pc_history_state.unapplied, 0);
        CHECK_EQ_U64(test, pc_history_state.events_dropped, 0);
    }
}

static void pc_history_set(uint32_t number, int64_t end_utc, int64_t time_us) {
    calendar_event_set event = {.start_utc = INT64_MIN, .end_utc = end_utc, .brand = 1, .status = 1};
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof event, .seq = 1, .time_us = time_us,
                    .cause = pc_history_source};
    history_kit_id(event.event_id, number);
    event.event_id[14] = (uint8_t)((number >> 8) & 0xFFu);
    pc_history_fold(&head, (const unsigned char *)&event);
}

static void pc_history_name(uint32_t number, int64_t time_us) {
    unsigned char room[sizeof(calendar_put_name) + 4];
    calendar_put_name event = {.text_bytes = 4};
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED, .len = sizeof room, .seq = 1, .time_us = time_us,
                    .cause = pc_history_source};
    history_kit_id(event.event_id, number);
    event.event_id[14] = (uint8_t)((number >> 8) & 0xFFu);
    memcpy(room, &event, sizeof event);
    memcpy(room + sizeof event, "Four", 4);
    pc_history_fold(&head, room);
}

static bool pc_history_holds(uint32_t number) {
    uint8_t event_id[16];
    history_kit_id(event_id, number);
    event_id[14] = (uint8_t)((number >> 8) & 0xFFu);
    return pc_history_find(event_id) != NULL;
}

static void t_pc_history_ended_events_never_push_out_what_came_live(ctest_t *test) {
    int64_t now_us = (int64_t)PC_HISTORY_NOW_S * 1000000;
    memset(&pc_history_state, 0, sizeof pc_history_state);
    pc_history_source = 10000;
    for (uint32_t number = 1; number <= PC_HISTORY_DATED; number++) pc_history_set(number, PC_HISTORY_NOW_S + 60, now_us);
    for (uint32_t number = PC_HISTORY_DATED + 1; number <= PC_HISTORY_LIVE; number++) pc_history_name(number, now_us);
    for (uint32_t number = 1000; number <= 1600; number++) {
        pc_history_source = number;
        pc_history_set(number, PC_HISTORY_NOW_S - 1000000 + number, now_us - 2000000000 + number);
    }
    for (uint32_t number = 1; number <= PC_HISTORY_LIVE; number++) CHECK(test, pc_history_holds(number));
    CHECK_EQ_U64(test, pc_history_state.events_dropped, 0);
    pc_history_set(PC_HISTORY_DATED + 1, PC_HISTORY_NOW_S + 60, now_us - 1);
    CHECK_EQ_U64(test, pc_history_state.events[PC_HISTORY_DATED].has_core, 1);
    CHECK_EQ_U64(test, pc_history_state.events[PC_HISTORY_DATED].has_name, 1);
}

static void t_pc_history_upcoming_event_never_replaces_an_upcoming_one(ctest_t *test) {
    int64_t now_us = (int64_t)PC_HISTORY_NOW_S * 1000000;
    memset(&pc_history_state, 0, sizeof pc_history_state);
    for (uint32_t number = 1; number <= POSTING_EVENT_BOOK_ROWS; number++) pc_history_set(number, PC_HISTORY_NOW_S + 60, now_us);
    pc_history_set(POSTING_EVENT_BOOK_ROWS + 1, PC_HISTORY_NOW_S + 60, now_us - 1);
    CHECK(test, !pc_history_holds(POSTING_EVENT_BOOK_ROWS + 1));
    for (uint32_t number = 1; number <= POSTING_EVENT_BOOK_ROWS; number++) CHECK(test, pc_history_holds(number));
    CHECK_EQ_U64(test, pc_history_state.events_dropped, 1);
}

CTEST_SUITE("posting_content_history",
            {"random_facts_end_as_the_highest_number_model", t_pc_history_random_facts_end_as_the_highest_number_model},
            {"ended_events_never_push_out_what_came_live", t_pc_history_ended_events_never_push_out_what_came_live},
            {"upcoming_event_never_replaces_an_upcoming_one", t_pc_history_upcoming_event_never_replaces_an_upcoming_one})
