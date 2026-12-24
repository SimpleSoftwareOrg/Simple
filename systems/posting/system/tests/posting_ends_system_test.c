#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { ENDS_POST = 31, ENDS_CHANNEL = 1 };
enum {
    ENDS_SEEN_BOT = 0xEE,
    ENDS_SEEN_FEED = 0xEC,
    ENDS_SEEN_BUSINESS = 0xEE,
    ENDS_SEEN_CONTAINER = 0x1EC,
    ENDS_SEEN_PUBLISH = 0xEE
};
_Static_assert((ENDS_SEEN_BOT | ENDS_SEEN_FEED | ENDS_SEEN_BUSINESS) == 0xEE, "the sends see every result together");
_Static_assert((ENDS_SEEN_CONTAINER | ENDS_SEEN_PUBLISH) == 0x1EE, "the two steps see every result together");
enum { ENDS_BOT = 1, ENDS_BUSINESS = 3, ENDS_FEED = 4, ENDS_PHOTO = 5 };

typedef enum ends_stage {
    ENDS_STAGE_SEND = 0,
    ENDS_STAGE_CHECK,
    ENDS_STAGE_CONTAINER,
    ENDS_STAGE_PUBLISH,
    ENDS_STAGE_EDIT,
    ENDS_STAGE_DELETE
} ends_stage;

typedef struct ends_case {
    ends_stage stage;
    uint8_t service;
    uint8_t outcome_class;
} ends_case;

static const char ends_bot_ok[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char ends_business_ok[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live99\",\"state\":\"LIVE\"}";
static const char ends_check_present[] =
    "{\"data\":[{\"id\":\"100000000001_901\",\"message\":\"An invented evening\","
    "\"created_time\":\"2027-01-15T08:05:00+0000\"}]}";
static const char ends_quota_free[] = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}";
static const char ends_id_ok[] = "{\"id\":\"1789000000001\"}";
static const char ends_nothing[] = "{\"data\":[]}";

static posting_bench ends_bench;
static uint32_t ends_seen;

static const pub_follow_state *ends_follow(void) {
    uint32_t bytes = 0;
    uint16_t sel = evplan_selector_named(&ends_bench.plan, 0, "editorial.pub_follow");
    return evplan_state(&ends_bench.plan, 0, sel, &bytes);
}

static const chan_sync_item *ends_queued(const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const chan_sync_book *book = posting_bench_sync(&ends_bench);
    uint32_t index = chan_sync_find_by_pub(book, pub_id);
    return index < CHAN_SYNC_QUEUE_CAP ? &book->items[index] : NULL;
}

static bool ends_state_waits(uint8_t state) {
    return state == EDITORIAL_PUB_DUE_STATE || state == EDITORIAL_PUB_IN_FLIGHT_STATE ||
           state == EDITORIAL_PUB_UNKNOWN_STATE;
}

static uint32_t ends_book_faults(void) {
    const publications_book *book = posting_bench_pubs(&ends_bench);
    uint32_t faults = 0;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &book->records[slot];
        const chan_sync_item *item;
        bool queued;
        if (rec->state == 0u || rec->mode != EDITORIAL_MODE_API) continue;
        item = ends_queued(rec->pub_id);
        queued = item != NULL && item->operation != CHANNELS_OP_DELETE;
        if (queued != ends_state_waits(rec->state)) faults++;
    }
    return faults;
}

static uint32_t ends_follow_faults(void) {
    const pub_follow_state *follow = ends_follow();
    uint32_t faults = 0;
    for (uint32_t slot = 0; slot < PUB_FOLLOW_ACTION_CAP; slot++) {
        const pub_follow_action *action = &follow->actions[slot];
        const chan_sync_item *item;
        bool open = action->status == PUB_FOLLOW_STATUS_PENDING || action->status == PUB_FOLLOW_STATUS_IN_FLIGHT;
        if (action->status == PUB_FOLLOW_STATUS_NONE) continue;
        item = ends_queued(action->pub_id);
        if (open != (item != NULL && item->operation == action->operation)) faults++;
    }
    return faults;
}

static uint32_t ends_queue_faults(void) {
    const chan_sync_book *book = posting_bench_sync(&ends_bench);
    static const uint8_t none[EDITORIAL_ID_BYTES];
    uint32_t faults = 0;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->phase == CHAN_PHASE_FREE || memcmp(item->pub_id, none, sizeof none) == 0) continue;
        if (publications_by_id(posting_bench_pubs(&ends_bench), item->pub_id) == NULL) faults++;
    }
    return faults;
}

static uint32_t ends_disagreements(void) {
    e2e_drain_editorial(&ends_bench, 10u);
    return ends_book_faults() + ends_follow_faults() + ends_queue_faults();
}

static const char *ends_good_body(const ends_case *given) {
    if (given->stage == ENDS_STAGE_CHECK) return ends_check_present;
    if (given->stage == ENDS_STAGE_DELETE) return "{\"ok\":true,\"result\":true}";
    if (given->service == ENDS_BOT) return ends_bot_ok;
    return given->service == ENDS_BUSINESS ? ends_business_ok : ends_id_ok;
}

static bool ends_answer_of(const ends_case *given, uint32_t number, e2e_answer_spec *out) {
    static const uint16_t codes[8] = {200u, 400u, 401u, 403u, 404u, 422u, 429u, 503u};
    const char *bodies[2] = {ends_good_body(given), ends_nothing};
    *out = (e2e_answer_spec){0};
    if (number < 16u) {
        out->status = codes[number / 2u];
        out->exchanged = 1u;
        out->body = bodies[number % 2u];
        return true;
    }
    number -= 14u;
    out->outcome = number / 2u >= 1u && number / 2u <= 9u ? (uint8_t)(number / 2u) : 9u;
    out->exchanged = (uint8_t)(number % 2u);
    return number / 2u <= 9u;
}

static void ends_note_results(void) {
    for (uint32_t index = 0; index < ends_bench.record_count; index++) {
        channels_ended ended;
        if (ends_bench.records[index].head.kind != CHANNELS_ENDED) continue;
        memcpy(&ended, ends_bench.records[index].payload, sizeof ended);
        ends_seen |= UINT32_C(1) << ended.result;
    }
}

static bool ends_flying(uint16_t operation) {
    const chan_sync_item *item = chan_sync_in_flight(posting_bench_sync(&ends_bench), ENDS_CHANNEL);
    return item != NULL && item->operation == operation;
}

static bool ends_give(const char *body) {
    e2e_answer_spec good = {.status = 200u, .exchanged = 1u, .body = body};
    if (e2e_answer_latest_go(&ends_bench, &good) != EVSTEP_DONE) return false;
    e2e_drain_editorial(&ends_bench, 5u);
    return true;
}

static bool ends_seed_event(void) {
    static const char title[] = "An invented evening";
    static unsigned char room[sizeof(calendar_put_name) + sizeof title];
    calendar_event_set core = {.start_utc = POSTING_BENCH_START_UTC + 7200, .end_utc = POSTING_BENCH_START_UTC + 10800,
                               .brand = 1u, .status = 1u};
    calendar_put_name named = {.text_bytes = sizeof title - 1u};
    editorial_rule_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    posting_bench_id(core.event_id, 0x20u, ENDS_POST);
    memcpy(named.event_id, core.event_id, sizeof named.event_id);
    memcpy(room, &named, sizeof named);
    memcpy(room + sizeof named, title, sizeof title - 1u);
    if (posting_bench_step(&ends_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone) != EVSTEP_DONE) return false;
    if (posting_bench_routed(&ends_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core) != EVSTEP_DONE) {
        return false;
    }
    return posting_bench_routed(&ends_bench, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, room,
                                sizeof named + sizeof title - 1u) == EVSTEP_DONE;
}

static bool ends_place(uint8_t service) {
    if (service == ENDS_BUSINESS) {
        return e2e_set_route_id(&ends_bench, ENDS_CHANNEL, EDITORIAL_ROUTE_ID_ACCOUNT, "100001") == EVSTEP_DONE &&
               e2e_set_route_id(&ends_bench, ENDS_CHANNEL, EDITORIAL_ROUTE_ID_LOCATION, "200002") == EVSTEP_DONE;
    }
    if (service == ENDS_FEED) return e2e_set_route_id(&ends_bench, ENDS_CHANNEL, 2u, "100000000001") == EVSTEP_DONE;
    if (service == ENDS_PHOTO) return e2e_set_route_id(&ends_bench, ENDS_CHANNEL, 7u, "17841400000000001") == EVSTEP_DONE;
    return e2e_set_route_id(&ends_bench, ENDS_CHANNEL, 1u, "-1009998887776") == EVSTEP_DONE;
}

static bool ends_open(const ends_case *given) {
    e2e_chan_spec chan = {.channel = ENDS_CHANNEL, .mode = 1u, .outcome_class = given->outcome_class,
                          .service = given->service, .flags = given->service == ENDS_PHOTO ? 40u : 3u,
                          .image_max = 4u};
    if (!e2e_open(&ends_bench) || e2e_set_channel(&ends_bench, &chan) != EVSTEP_DONE) return false;
    if (!ends_place(given->service) || !ends_seed_event()) return false;
    if (e2e_set_image_base(&ends_bench, "https://media.example.test/") != EVSTEP_DONE) return false;
    return e2e_set_switch(&ends_bench, ENDS_CHANNEL, 1u) == EVSTEP_DONE;
}

static bool ends_start_send(const ends_case *given) {
    e2e_post_spec post = {.num = ENDS_POST, .channel = ENDS_CHANNEL, .mode = 1u, .text = "An invented evening",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    if (!ends_open(given)) return false;
    if (given->service == ENDS_PHOTO) {
        post.has_image = 1u;
        post.variant = "poster";
        if (e2e_seed_event_image(&ends_bench, ENDS_POST, "poster", "https://media.example.test/poster.jpg") != EVSTEP_DONE) {
            return false;
        }
    }
    if (e2e_schedule_to_due(&ends_bench, &post) != EVSTEP_DONE) return false;
    if (e2e_tick_channels(&ends_bench, 1u) != EVSTEP_DONE) return false;
    if (given->service != ENDS_PHOTO) return true;
    return ends_give(ends_quota_free) && e2e_tick_channels(&ends_bench, 1u) == EVSTEP_DONE;
}

static bool ends_change_text(void) {
    posting_bench_call call = {.num = ENDS_POST, .rev = 1u, .person = 9u, .actor = 1u, .reason = 1u,
                               .text = "A changed evening"};
    if (posting_bench_stale(&ends_bench, &call) != EVSTEP_DONE) return false;
    call.rev = 2u;
    if (posting_bench_edit(&ends_bench, &call) != EVSTEP_DONE) return false;
    call.actor = 2u;
    return posting_bench_approve(&ends_bench, &call) == EVSTEP_DONE;
}

static bool ends_start_follow(ends_stage stage) {
    posting_bench_call call = {.num = ENDS_POST, .rev = 1u, .person = 9u, .actor = 2u, .text = ""};
    if (!ends_give(ends_bot_ok)) return false;
    if (stage == ENDS_STAGE_DELETE && posting_bench_withdraw(&ends_bench, &call) != EVSTEP_DONE) return false;
    if (stage == ENDS_STAGE_EDIT && !ends_change_text()) return false;
    return e2e_tick_channels(&ends_bench, 1u) == EVSTEP_DONE;
}

static bool ends_start_check(void) {
    e2e_answer_spec lost = {.outcome = OUTCALL_OUTCOME_UNKNOWN, .exchanged = 1u};
    if (e2e_answer_latest_go(&ends_bench, &lost) != EVSTEP_DONE) return false;
    e2e_drain_editorial(&ends_bench, 5u);
    return e2e_tick_kind(&ends_bench, CHANNELS_CLOCK_TICK, 1u) == EVSTEP_DONE &&
           e2e_tick_channels(&ends_bench, 61u) == EVSTEP_DONE;
}

static bool ends_start_publish(void) {
    return ends_give(ends_id_ok) && e2e_tick_channels(&ends_bench, 1u) == EVSTEP_DONE;
}

static bool ends_start_stage(ends_stage stage) {
    if (stage == ENDS_STAGE_CHECK) return ends_start_check();
    if (stage == ENDS_STAGE_PUBLISH) return ends_start_publish();
    if (stage == ENDS_STAGE_EDIT || stage == ENDS_STAGE_DELETE) return ends_start_follow(stage);
    return true;
}

static bool ends_reach(const ends_case *given) {
    static const uint16_t operations[6] = {
        CHANNELS_OP_SEND, CHANNELS_OP_CHECK, CHANNELS_OP_SEND,
        CHANNELS_OP_PUBLISH_STEP, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    return ends_start_send(given) && ends_start_stage(given->stage) && ends_flying(operations[given->stage]);
}

static uint32_t ends_later_disagreements(void) {
    uint32_t faults = ends_disagreements();
    if (e2e_set_switch(&ends_bench, ENDS_CHANNEL, 1u) != EVSTEP_DONE) faults++;
    if (e2e_tick_channels(&ends_bench, 1u) != EVSTEP_DONE) faults++;
    faults += ends_disagreements();
    if (!posting_bench_restart(&ends_bench)) faults++;
    return faults + ends_disagreements();
}

static void ends_walk(ctest_t *test, const ends_case *given) {
    e2e_answer_spec answer;
    for (uint32_t number = 0; ends_answer_of(given, number, &answer); number++) {
        CHECK(test, ends_reach(given));
        CHECK_EQ_U64(test, ends_disagreements(), 0u);
        CHECK_EQ_I64(test, e2e_answer_latest_go(&ends_bench, &answer), EVSTEP_DONE);
        ends_note_results();
        CHECK_EQ_U64(test, ends_later_disagreements(), 0u);
    }
}

static void ends_walk_classes(ctest_t *test, ends_stage stage, uint8_t service, uint8_t classes) {
    for (uint8_t outcome_class = 1u; outcome_class <= classes; outcome_class++) {
        ends_case given = {stage, service, outcome_class};
        ends_walk(test, &given);
    }
}

static void t_ends_bot_send_leaves_book_and_queue_alike(ctest_t *test) {
    ends_seen = 0u;
    ends_walk_classes(test, ENDS_STAGE_SEND, ENDS_BOT, 3u);
    CHECK_EQ_U64(test, ends_seen, ENDS_SEEN_BOT);
}

static void t_ends_feed_send_leaves_book_and_queue_alike(ctest_t *test) {
    ends_seen = 0u;
    ends_walk_classes(test, ENDS_STAGE_SEND, ENDS_FEED, 1u);
    CHECK_EQ_U64(test, ends_seen, ENDS_SEEN_FEED);
}

static void t_ends_business_send_leaves_book_and_queue_alike(ctest_t *test) {
    ends_seen = 0u;
    ends_walk_classes(test, ENDS_STAGE_SEND, ENDS_BUSINESS, 3u);
    CHECK_EQ_U64(test, ends_seen, ENDS_SEEN_BUSINESS);
}

static void t_ends_check_leaves_book_and_queue_alike(ctest_t *test) {
    ends_case given = {ENDS_STAGE_CHECK, ENDS_FEED, 1u};
    ends_walk(test, &given);
}

static void t_ends_container_leaves_book_and_queue_alike(ctest_t *test) {
    ends_seen = 0u;
    ends_walk_classes(test, ENDS_STAGE_CONTAINER, ENDS_PHOTO, 2u);
    CHECK_EQ_U64(test, ends_seen, ENDS_SEEN_CONTAINER);
}

static void t_ends_publish_leaves_book_and_queue_alike(ctest_t *test) {
    ends_seen = 0u;
    ends_walk_classes(test, ENDS_STAGE_PUBLISH, ENDS_PHOTO, 2u);
    CHECK_EQ_U64(test, ends_seen, ENDS_SEEN_PUBLISH);
}

static void t_ends_edit_leaves_book_and_queue_alike(ctest_t *test) {
    ends_walk_classes(test, ENDS_STAGE_EDIT, ENDS_BOT, 2u);
}

static void t_ends_delete_leaves_book_and_queue_alike(ctest_t *test) {
    ends_walk_classes(test, ENDS_STAGE_DELETE, ENDS_BOT, 2u);
}

static bool ends_withdraw_because(uint8_t reason) {
    editorial_note_wanted wanted = {.revision = 1u, .reason = reason, .actor = 1u, .sender = 1u};
    if (reason == EDITORIAL_WITHDRAW_PERSON) {
        wanted.person = 9u;
        wanted.actor = 2u;
        wanted.sender = 2u;
    }
    posting_bench_id(wanted.post_id, 0x10u, ENDS_POST);
    return posting_bench_step(&ends_bench, EDITORIAL_WITHDRAW_WANTED, &wanted, sizeof wanted) == EVSTEP_DONE;
}

static const posts_entry *ends_post(void) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    posting_bench_id(post_id, 0x10u, ENDS_POST);
    return posts_find(posting_bench_posts(&ends_bench), post_id);
}

static void t_ends_a_post_withdrawn_in_the_air_is_deleted(ctest_t *test) {
    static const uint8_t reasons[2] = {EDITORIAL_WITHDRAW_PERSON, EDITORIAL_WITHDRAW_EVENT_CANCELLED};
    ends_case given = {ENDS_STAGE_SEND, ENDS_BOT, 2u};
    for (uint32_t index = 0; index < 2u; index++) {
        CHECK(test, ends_reach(&given));
        CHECK(test, ends_withdraw_because(reasons[index]));
        CHECK(test, ends_post() != NULL && ends_post()->state == EDITORIAL_POST_WITHDRAWN_STATE);
        CHECK(test, ends_flying(CHANNELS_OP_SEND));
        CHECK(test, ends_give(ends_bot_ok));
        CHECK_EQ_I64(test, e2e_tick_channels(&ends_bench, 1u), EVSTEP_DONE);
        CHECK(test, ends_flying(CHANNELS_OP_DELETE));
        CHECK(test, ends_give("{\"ok\":true,\"result\":true}"));
        CHECK_EQ_U64(test, ends_later_disagreements(), 0u);
        CHECK_EQ_U64(test, e2e_area_count_kind(&ends_bench, EDITORIAL_PUB_FOLLOW_ALERT), 0u);
    }
}

static void t_ends_what_cannot_be_deleted_is_told_to_a_person(ctest_t *test) {
    ends_case given = {ENDS_STAGE_PUBLISH, ENDS_PHOTO, 2u};
    CHECK(test, ends_reach(&given));
    CHECK(test, ends_withdraw_because(EDITORIAL_WITHDRAW_EVENT_CANCELLED));
    CHECK(test, ends_give(ends_id_ok));
    CHECK_EQ_U64(test, e2e_area_count_kind(&ends_bench, EDITORIAL_PUB_FOLLOW_ALERT), 1u);
    CHECK_EQ_I64(test, e2e_tick_channels(&ends_bench, 1u), EVSTEP_DONE);
    CHECK(test, !ends_flying(CHANNELS_OP_DELETE));
}

CTEST_SUITE("posting_ends_system",
            {"a_post_withdrawn_in_the_air_is_deleted", t_ends_a_post_withdrawn_in_the_air_is_deleted},
            {"what_cannot_be_deleted_is_told_to_a_person", t_ends_what_cannot_be_deleted_is_told_to_a_person},
            {"bot_send_leaves_book_and_queue_alike", t_ends_bot_send_leaves_book_and_queue_alike},
            {"feed_send_leaves_book_and_queue_alike", t_ends_feed_send_leaves_book_and_queue_alike},
            {"business_send_leaves_book_and_queue_alike", t_ends_business_send_leaves_book_and_queue_alike},
            {"check_leaves_book_and_queue_alike", t_ends_check_leaves_book_and_queue_alike},
            {"container_leaves_book_and_queue_alike", t_ends_container_leaves_book_and_queue_alike},
            {"publish_leaves_book_and_queue_alike", t_ends_publish_leaves_book_and_queue_alike},
            {"edit_leaves_book_and_queue_alike", t_ends_edit_leaves_book_and_queue_alike},
            {"delete_leaves_book_and_queue_alike", t_ends_delete_leaves_book_and_queue_alike})
