#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { SERVICES_SOON = POSTING_BENCH_START_UTC + 50, SERVICES_ROWS = 8, SERVICES_MOVE_S = 3600, SERVICES_LOOK_S = 601, SERVICES_LOOKS = 6,
       SERVICES_CAN_BOTH = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE };

typedef struct services_case {
    const char *online;
    const char *empty;
    const char *typed;
    uint8_t channel;
    uint8_t reserved[7];
} services_case;

typedef struct services_row {
    uint16_t flags;
    bool same_place;
    bool is_typed;
} services_row;

static const services_case SERVICES_GOOGLE = {
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}", "{\"localPosts\":[]}",
    ",\"outcome\":\"online\",\"message\":\"live99\"", 3, {0}};
static const services_case SERVICES_PAGE = {"{\"id\":\"101\",\"post_id\":\"100000000001_42\"}", "{\"data\":[]}",
                                            ",\"outcome\":\"online\",\"message\":\"100000000001_42\"", 4, {0}};

static uint32_t services_started(uint16_t operation) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t count = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        channels_started started;
        if (rec.head.kind == CHANNELS_STARTED && rec.head.len == sizeof started) {
            memcpy(&started, rec.payload, sizeof started);
            if (started.operation == operation) count += 1u;
        }
        offset += rec.size;
    }
    return count;
}

static void services_wait(ctest_t *test) {
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
}

static void services_look(ctest_t *test, const services_case *service) {
    const e2e_answer_spec empty = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = service->empty};
    for (uint32_t round = 0; round < SERVICES_LOOKS; round++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), SERVICES_LOOK_S), EVSTEP_DONE);
        (void)e2e_answer_latest_go(approval_kit_bench(), &empty);
        e2e_drain_editorial(approval_kit_bench(), 3u);
    }
}

static void services_type(ctest_t *test, const services_case *service) {
    char args[160] = "{\"pub_id\":\"";
    size_t used = strlen(args);
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {0};
    (void)publications_key(approval_kit_post()->post_id, 1u, service->channel, pub_id);
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(args + used + 2u * index, sizeof args - used - 2u * index, "%02x", (unsigned)pub_id[index]);
    }
    used += 2u * EDITORIAL_ID_BYTES;
    (void)snprintf(args + used, sizeof args - used, "\"%s}", service->typed);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_RESOLVE, args));
    e2e_drain_editorial(approval_kit_bench(), 3u);
}

static void services_go_live(ctest_t *test, const services_case *service, const services_row *row) {
    static const e2e_answer_spec lost = {.status = 502u, .outcome = 0u, .exchanged = 1u, .body = "{\"bad\":true}"};
    approval_kit_open(test, service->channel, row->flags);
    approval_kit_schedule(test, service->channel, SERVICES_SOON);
    approval_kit_run_to_call(test);
    if (!row->is_typed) {
        approval_kit_answer(test, service->online);
        return;
    }
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &lost), EVSTEP_DONE);
    e2e_drain_editorial(approval_kit_bench(), 3u);
    services_look(test, service);
    services_type(test, service);
}

static services_row services_row_of(uint32_t index, uint16_t other) {
    return (services_row){.flags = (index & 1u) != 0 ? SERVICES_CAN_BOTH : other, .same_place = (index & 2u) != 0, .is_typed = (index & 4u) != 0};
}

static bool services_may(const services_row *row) {
    return row->flags == SERVICES_CAN_BOTH && row->same_place && !row->is_typed;
}

static void services_taken_down(ctest_t *test, const services_case *service, const services_row *row) {
    services_go_live(test, service, row);
    if (!row->same_place) approval_kit_move_place(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_says("Simple has deleted nothing") != services_may(row));
    services_wait(test);
    if (!services_may(row)) approval_kit_restart(test);
    services_wait(test);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_DELETE), services_may(row) ? 1u : 0u);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_EDIT), 0u);
}

static void services_changed(ctest_t *test, const services_case *service, const services_row *row) {
    services_go_live(test, service, row);
    approval_kit_event(test, APPROVAL_KIT_START + SERVICES_MOVE_S, 1);
    services_wait(test);
    if (!row->same_place) approval_kit_move_place(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("Simple has changed nothing") == ((row->is_typed || !row->same_place) && (row->flags & EDITORIAL_CHAN_CAN_EDIT) != 0));
    services_wait(test);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_EDIT), services_may(row) ? 1u : 0u);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_SEND), 1u);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_DELETE), 0u);
}

static void services_all_deletions(ctest_t *test, const services_case *service) {
    for (uint32_t index = 0; index < SERVICES_ROWS; index++) {
        const services_row row = services_row_of(index, EDITORIAL_CHAN_CAN_EDIT);
        services_taken_down(test, service, &row);
    }
}

static void services_all_changes(ctest_t *test, const services_case *service) {
    for (uint32_t index = 0; index < SERVICES_ROWS; index++) {
        const services_row row = services_row_of(index, EDITORIAL_CHAN_CAN_DELETE);
        services_changed(test, service, &row);
    }
}

static void services_stopped(ctest_t *test, const services_case *service) {
    const services_row row = {.flags = SERVICES_CAN_BOTH, .same_place = true, .is_typed = true};
    services_go_live(test, service, &row);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), service->channel, 0), EVSTEP_DONE);
    approval_kit_event(test, APPROVAL_KIT_START + SERVICES_MOVE_S, 1);
    services_wait(test);
    CHECK(test, approval_kit_approve(test));
    services_wait(test);
    approval_kit_restart(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), service->channel, 1), EVSTEP_DONE);
    services_wait(test);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_EDIT), 0u);
    CHECK_EQ_U64(test, services_started(CHANNELS_OP_SEND), 1u);
}

static void t_services_a_typed_change_stays_when_the_channel_goes_on(ctest_t *test) {
    services_stopped(test, &SERVICES_GOOGLE);
    services_stopped(test, &SERVICES_PAGE);
}

static void t_services_google_deletes_only_our_message_in_our_place(ctest_t *test) { services_all_deletions(test, &SERVICES_GOOGLE); }
static void t_services_google_changes_only_our_message_in_our_place(ctest_t *test) { services_all_changes(test, &SERVICES_GOOGLE); }
static void t_services_page_deletes_only_our_message_in_our_place(ctest_t *test) { services_all_deletions(test, &SERVICES_PAGE); }
static void t_services_page_changes_only_our_message_in_our_place(ctest_t *test) { services_all_changes(test, &SERVICES_PAGE); }

CTEST_SUITE("posting_rule_services",
            {"a_typed_change_stays_when_the_channel_goes_on", t_services_a_typed_change_stays_when_the_channel_goes_on},
            {"google_deletes_only_our_message_in_our_place", t_services_google_deletes_only_our_message_in_our_place},
            {"google_changes_only_our_message_in_our_place", t_services_google_changes_only_our_message_in_our_place},
            {"page_deletes_only_our_message_in_our_place", t_services_page_deletes_only_our_message_in_our_place},
            {"page_changes_only_our_message_in_our_place", t_services_page_changes_only_our_message_in_our_place})
