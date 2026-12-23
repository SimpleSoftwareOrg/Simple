#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { MENDED_POST = 31, MENDED_CHANNEL = 1 };
enum { MENDED_BOT = 1, MENDED_BUSINESS = 3, MENDED_FEED = 4 };
enum { MENDED_CAN_BOTH = 3, MENDED_CAN_EDIT = 1 };

typedef struct mended_case {
    uint8_t service;
    uint8_t reason;
    uint8_t in_the_air;
    uint8_t restart;
    e2e_answer_spec edit;
} mended_case;

static posting_bench mended_bench;

static const char mended_bot_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char mended_business_ok[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}";

static e2e_answer_spec mended_good(uint8_t service) {
    static const char *const bodies[5] = {"", mended_bot_ok, "", mended_business_ok, "{\"id\":\"100000000001_901\"}"};
    return (e2e_answer_spec){.status = 200u, .exchanged = 1u, .body = bodies[service]};
}

static e2e_answer_spec mended_changed(uint8_t service) {
    if (service != MENDED_FEED) return mended_good(service);
    return (e2e_answer_spec){.status = 200u, .exchanged = 1u, .body = "{\"success\":true}"};
}

static bool mended_give(const e2e_answer_spec *answer) {
    if (e2e_answer_latest_go(&mended_bench, answer) != EVSTEP_DONE) return false;
    e2e_drain_editorial(&mended_bench, 5u);
    return true;
}

static bool mended_flying(uint16_t operation) {
    const chan_sync_item *item = chan_sync_in_flight(posting_bench_sync(&mended_bench), MENDED_CHANNEL);
    return item != NULL && item->operation == operation;
}

static bool mended_place(uint8_t service) {
    if (service == MENDED_FEED) return e2e_set_route_id(&mended_bench, MENDED_CHANNEL, 2u, "100000000001") == EVSTEP_DONE;
    if (service == MENDED_BOT) return e2e_set_route_id(&mended_bench, MENDED_CHANNEL, 1u, "-1009998887776") == EVSTEP_DONE;
    return e2e_set_route_id(&mended_bench, MENDED_CHANNEL, EDITORIAL_ROUTE_ID_ACCOUNT, "100001") == EVSTEP_DONE &&
           e2e_set_route_id(&mended_bench, MENDED_CHANNEL, EDITORIAL_ROUTE_ID_LOCATION, "200002") == EVSTEP_DONE;
}

static bool mended_seed_event(void) {
    static const char title[] = "An invented evening";
    static unsigned char room[sizeof(calendar_put_name) + sizeof title];
    calendar_event_set core = {.start_utc = POSTING_BENCH_START_UTC + 7200, .end_utc = POSTING_BENCH_START_UTC + 10800,
                               .brand = 1u, .status = 1u};
    calendar_put_name named = {.text_bytes = sizeof title - 1u};
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    uint32_t bytes = sizeof named + sizeof title - 1u;
    posting_bench_id(core.event_id, 0x20u, MENDED_POST);
    memcpy(named.event_id, core.event_id, sizeof named.event_id);
    memcpy(room, &named, sizeof named);
    memcpy(room + sizeof named, title, sizeof title - 1u);
    if (posting_bench_step(&mended_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone) != EVSTEP_DONE) return false;
    if (posting_bench_routed(&mended_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core) != EVSTEP_DONE) return false;
    return posting_bench_routed(&mended_bench, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, room, bytes) == EVSTEP_DONE;
}

static bool mended_goes_live(uint8_t service, uint16_t flags) {
    e2e_chan_spec channel = {.channel = MENDED_CHANNEL, .mode = 1u, .outcome_class = 2u, .service = service, .flags = flags};
    e2e_post_spec post = {.num = MENDED_POST, .channel = MENDED_CHANNEL, .mode = 1u, .text = "An invented evening",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    e2e_answer_spec good = mended_good(service);
    if (!e2e_open(&mended_bench) || e2e_set_channel(&mended_bench, &channel) != EVSTEP_DONE) return false;
    if (!mended_place(service) || !mended_seed_event()) return false;
    if (e2e_set_switch(&mended_bench, MENDED_CHANNEL, 1u) != EVSTEP_DONE) return false;
    if (e2e_schedule_to_due(&mended_bench, &post) != EVSTEP_DONE) return false;
    return e2e_tick_channels(&mended_bench, 1u) == EVSTEP_DONE && mended_give(&good);
}

static bool mended_change(uint32_t revision) {
    posting_bench_call call = {.num = MENDED_POST, .rev = revision, .person = 9u, .actor = 1u, .reason = 1u,
                               .text = "A changed evening"};
    if (posting_bench_stale(&mended_bench, &call) != EVSTEP_DONE) return false;
    call.rev = revision + 1u;
    if (posting_bench_edit(&mended_bench, &call) != EVSTEP_DONE) return false;
    call.actor = 2u;
    if (posting_bench_approve(&mended_bench, &call) != EVSTEP_DONE) return false;
    return e2e_tick_channels(&mended_bench, 1u) == EVSTEP_DONE && mended_flying(CHANNELS_OP_EDIT);
}

static bool mended_withdraw(uint32_t revision, uint8_t reason) {
    editorial_note_wanted wanted = {.revision = revision, .reason = reason, .actor = 1u, .sender = 1u};
    if (reason == EDITORIAL_WITHDRAW_PERSON) {
        wanted.person = 9u;
        wanted.actor = 2u;
        wanted.sender = 2u;
    }
    posting_bench_id(wanted.post_id, 0x10u, MENDED_POST);
    return posting_bench_step(&mended_bench, EDITORIAL_WITHDRAW_WANTED, &wanted, sizeof wanted) == EVSTEP_DONE;
}

static uint32_t mended_requests(void) {
    return e2e_area_count_kind(&mended_bench, CHANNELS_OUTCALL_REQUEST);
}

static void mended_expect_one_delete(ctest_t *test) {
    static const e2e_answer_spec gone = {.status = 200u, .exchanged = 1u, .body = "{\"ok\":true,\"result\":true}"};
    uint32_t calls;
    CHECK_EQ_I64(test, e2e_tick_channels(&mended_bench, 1u), EVSTEP_DONE);
    CHECK(test, mended_flying(CHANNELS_OP_DELETE));
    calls = mended_requests();
    CHECK(test, mended_give(&gone));
    CHECK_EQ_I64(test, e2e_tick_channels(&mended_bench, 400u), EVSTEP_DONE);
    CHECK(test, !mended_flying(CHANNELS_OP_DELETE));
    CHECK_EQ_U64(test, mended_requests(), calls);
}

static bool mended_ends(const mended_case *given) {
    if (given->in_the_air != 0 && (!mended_withdraw(2u, given->reason) || !mended_flying(CHANNELS_OP_EDIT))) return false;
    if (given->restart != 0 && !posting_bench_restart(&mended_bench)) return false;
    if (!mended_give(&given->edit)) return false;
    return given->in_the_air != 0 || mended_withdraw(2u, given->reason);
}

static void mended_walk(ctest_t *test, const mended_case *given) {
    CHECK(test, mended_goes_live(given->service, MENDED_CAN_BOTH));
    CHECK(test, mended_change(1u));
    CHECK(test, mended_ends(given));
    mended_expect_one_delete(test);
    CHECK_EQ_U64(test, e2e_area_count_kind(&mended_bench, EDITORIAL_PUB_FOLLOW_OP), 2u);
}

static void t_mended_message_of_a_cancelled_event_is_deleted(ctest_t *test) {
    static const uint8_t services[3] = {MENDED_BOT, MENDED_BUSINESS, MENDED_FEED};
    for (uint32_t index = 0; index < 3u; index++) {
        mended_case given = {.service = services[index], .reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED,
                             .edit = mended_changed(services[index])};
        mended_walk(test, &given);
    }
}

static void t_mended_message_goes_when_a_person_withdraws(ctest_t *test) {
    mended_case given = {.service = MENDED_BOT, .reason = EDITORIAL_WITHDRAW_PERSON, .edit = mended_good(MENDED_BOT)};
    mended_walk(test, &given);
}

static void t_mended_deletion_waits_for_the_edit_in_the_air(ctest_t *test) {
    const e2e_answer_spec ends[3] = {mended_good(MENDED_BOT), {.status = 400u, .exchanged = 1u, .body = "{\"ok\":false}"},
                                     {.outcome = OUTCALL_OUTCOME_UNKNOWN, .exchanged = 1u}};
    for (uint32_t index = 0; index < 12u; index++) {
        mended_case given = {.service = MENDED_BOT, .reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED, .edit = ends[index % 3u]};
        given.in_the_air = index / 3u % 2u == 0u;
        given.restart = index >= 6u;
        mended_walk(test, &given);
    }
}

static void t_mended_twice_the_message_is_deleted_once(ctest_t *test) {
    static const uint8_t services[3] = {MENDED_BOT, MENDED_BUSINESS, MENDED_FEED};
    for (uint32_t index = 0; index < 3u; index++) {
        e2e_answer_spec changed = mended_changed(services[index]);
        CHECK(test, mended_goes_live(services[index], MENDED_CAN_BOTH));
        CHECK(test, mended_change(1u));
        CHECK(test, mended_give(&changed));
        CHECK(test, mended_change(2u));
        CHECK(test, mended_give(&changed));
        CHECK(test, mended_withdraw(3u, EDITORIAL_WITHDRAW_EVENT_CANCELLED));
        mended_expect_one_delete(test);
        CHECK_EQ_U64(test, e2e_area_count_kind(&mended_bench, EDITORIAL_PUB_FOLLOW_OP), 3u);
    }
}

static void t_mended_message_that_cannot_be_deleted_is_told_to_a_person(ctest_t *test) {
    e2e_answer_spec good = mended_good(MENDED_BOT);
    CHECK(test, mended_goes_live(MENDED_BOT, MENDED_CAN_EDIT));
    CHECK(test, mended_change(1u));
    CHECK(test, mended_give(&good));
    CHECK(test, mended_withdraw(2u, EDITORIAL_WITHDRAW_EVENT_CANCELLED));
    CHECK_EQ_U64(test, e2e_area_count_kind(&mended_bench, EDITORIAL_PUB_FOLLOW_ALERT), 1u);
    CHECK(test, mended_withdraw(2u, EDITORIAL_WITHDRAW_EVENT_CANCELLED));
    CHECK_EQ_U64(test, e2e_area_count_kind(&mended_bench, EDITORIAL_PUB_FOLLOW_ALERT), 1u);
    CHECK_EQ_I64(test, e2e_tick_channels(&mended_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, mended_requests(), 2u);
}

static void t_mended_message_whose_deletion_fails_is_told_to_a_person(ctest_t *test) {
    static const e2e_answer_spec ends[2] = {{.status = 400u, .exchanged = 1u, .body = "{\"ok\":false}"},
                                            {.outcome = OUTCALL_OUTCOME_UNKNOWN, .exchanged = 1u}};
    e2e_answer_spec good = mended_good(MENDED_BOT);
    for (uint32_t index = 0; index < 2u; index++) {
        const posting_alerts_state *alerts;
        uint32_t told = 0;
        CHECK(test, mended_goes_live(MENDED_BOT, MENDED_CAN_BOTH));
        CHECK(test, mended_change(1u));
        CHECK(test, mended_give(&good));
        CHECK(test, mended_withdraw(2u, EDITORIAL_WITHDRAW_EVENT_CANCELLED));
        CHECK_EQ_I64(test, e2e_tick_channels(&mended_bench, 1u), EVSTEP_DONE);
        CHECK(test, mended_give(&ends[index]));
        alerts = posting_bench_alerts(&mended_bench);
        for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) told += alerts->records[slot].active != 0 ? 1u : 0u;
        CHECK_EQ_U64(test, told, 1u);
    }
}

CTEST_SUITE("posting_corrected_system",
            {"message_of_a_cancelled_event_is_deleted", t_mended_message_of_a_cancelled_event_is_deleted},
            {"message_goes_when_a_person_withdraws", t_mended_message_goes_when_a_person_withdraws},
            {"deletion_waits_for_the_edit_in_the_air", t_mended_deletion_waits_for_the_edit_in_the_air},
            {"twice_the_message_is_deleted_once", t_mended_twice_the_message_is_deleted_once},
            {"message_that_cannot_be_deleted_is_told_to_a_person", t_mended_message_that_cannot_be_deleted_is_told_to_a_person},
            {"message_whose_deletion_fails_is_told_to_a_person", t_mended_message_whose_deletion_fails_is_told_to_a_person})
