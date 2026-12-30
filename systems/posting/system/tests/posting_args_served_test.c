#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_args_kit.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum { ARGS_CALLS = 32, ARGS_ROOM = 2048, ARGS_ARENA = 262144, ARGS_OWNER = 1 };

typedef struct args_call {
    const char *args;
    uint16_t slot;
    uint16_t tool;
} args_call;

typedef struct args_event {
    const void *head;
    size_t head_bytes;
    const char *tail;
    uint16_t kind;
} args_event;

static const args_call ARGS_OWNER_CALLS[ARGS_CALLS] = {
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 9u,
     .args = "{\"section\":\"all\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 11u,
     .args = "{\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,\"image_rule\":1,\"image_min\":0,"
             "\"image_max\":1,\"flags\":0,\"media_formats\":1,\"text_max_chars\":2200,\"caption_max_chars\":900,"
             "\"image_max_bytes\":1048576,\"sched_min_s\":0,\"sched_max_s\":86400,\"rate_per_day\":20,\"rate_per_hour\":5,"
             "\"min_gap_s\":60,\"title_max_chars\":80,\"hashtag_max\":5,\"image_min_width\":320,\"image_min_height\":320,"
             "\"aspect_min_x1000\":800,\"aspect_max_x1000\":1900,\"aspect_pref_x1000\":1000,\"langs\":[\"en\"],\"name\":\"chan\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 10u,
     .args = "{\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"chan\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 12u,
     .args = "{\"route_id\":1,\"channel\":1,\"brand\":1,\"kind_mask\":15,\"enabled\":true,\"lang\":\"en\",\"lead_s\":0,"
             "\"flags\":0}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 13u,
     .args = "{\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 14u,
     .args = "{\"base_url\":\"https://media.venue-example.test/img\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 15u,
     .args = "{\"missed_limit_s\":600,\"planning_window_days\":14}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 16u,
     .args = "{\"person\":2,\"role\":2}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 17u,
     .args = "{\"person\":2,\"enabled\":true}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
             "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"cadence\",\"channel\":1,\"lead_s\":3600,\"min_gap_s\":600,\"max_per_day\":3,\"pref_hour\":17,"
             "\"pref_minute\":30,\"quiet_weekdays\":1,\"forbid_prices\":true,\"order_rank\":1}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"quiet_date_add\",\"local_day\":21000}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"quiet_date_remove\",\"local_day\":21000}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"term_add\",\"term\":\"sample\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"term_remove\",\"term\":\"sample\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"slot_set\",\"event_id\":\"000102030405060708090a0b0c0d0e0f\",\"channel\":1,"
             "\"due_utc\":1800086400}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"slot_remove\",\"event_id\":\"000102030405060708090a0b0c0d0e0f\",\"channel\":1}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"week_batch_add\",\"channel\":1}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"week_batch_remove\",\"channel\":1}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1,\"story\":true}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"route_form\",\"route_id\":1,\"channel\":1,\"enabled\":true,\"parts\":[\"title\"],"
             "\"date_style\":\"short\",\"lang_two\":\"bg\",\"text_max_chars\":200,\"image_max\":1,\"variants\":[\"square\"]}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"as=jpeg/\"}"},
    {.slot = POSTING_EDITORIAL_SLOT, .tool = 18u,
     .args = "{\"kind\":\"notices\",\"daily\":\"10:00\",\"quiet_from\":\"23:00\",\"quiet_to\":\"09:00\",\"chat\":\"-1001234567890\"}"},
    {.slot = POSTING_CHANNELS_SLOT, .tool = 0u,
     .args = "{\"channel\":1}"},
    {.slot = POSTING_CHANNELS_SLOT, .tool = 1u,
     .args = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true,\"leaves\":\"0123456789abcdef\",\"from\":1}"},
    {.slot = POSTING_CHANNELS_SLOT, .tool = 2u,
     .args = "{\"first_delay_s\":120,\"repeat_s\":600,\"watch_days\":7,\"channel\":1,"
             "\"pub_id\":\"0102030405060708090a0b0c0d0e0f10\",\"until_utc\":1800009999}"},
    {.slot = POSTING_CHANNELS_SLOT, .tool = 3u,
     .args = "{\"channel\":1}"},
    {.slot = POSTING_ASSIST_SLOT, .tool = 3u,
     .args = "{\"channel\":7}"},
    {.slot = POSTING_ASSIST_SLOT, .tool = 4u,
     .args = "{\"person\":2,\"enabled\":true}"},
    {.slot = POSTING_ASSIST_SLOT, .tool = 5u,
     .args = "{\"channel\":7,\"site_id\":42,\"flags\":1}"},
    {.slot = POSTING_ASSIST_SLOT, .tool = 6u,
     .args = "{\"lease_minutes\":30}"},
    {.slot = POSTING_ASSIST_SLOT, .tool = 7u,
     .args = "{\"channel\":7,\"name\":\"site_pb\","
             "\"playbook_hash\":\"abababababababababababababababababababababababababababababababab\"}"},
};

static posting_bench args_bench;
static unsigned char args_payload[sizeof(call_request) + ARGS_ROOM];
static _Alignas(16) unsigned char args_arena[ARGS_ARENA];

static void args_send(ctest_t *test, const args_event *event) {
    size_t tail_bytes = strlen(event->tail);
    size_t bytes = event->head_bytes + tail_bytes;
    CHECK(test, bytes <= sizeof args_payload);
    memcpy(args_payload, event->head, event->head_bytes);
    memcpy(args_payload + event->head_bytes, event->tail, tail_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(&args_bench, event->kind, args_payload, (uint32_t)bytes), EVSTEP_DONE);
}

static void args_open_with_owner(ctest_t *test) {
    people_added person = {.person = ARGS_OWNER, .name_bytes = 5u, .email_bytes = 24u};
    people_owners_seeded owners = {.count = 1u, .email_1_bytes = 24u};
    ev_started started = {.starts = 1u};
    CHECK(test, e2e_open(&args_bench));
    CHECK_EQ_I64(test, posting_bench_step(&args_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    args_send(test, &(args_event){.kind = POSTING_FOREIGN_PEOPLE_ADDED, .head = &person, .head_bytes = sizeof person,
                                  .tail = "Ownerowner@venue-example.test"});
    args_send(test, &(args_event){.kind = POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, .head = &owners,
                                  .head_bytes = sizeof owners, .tail = "owner@venue-example.test"});
}

static const posting_bench_record *args_reply(void) {
    static const uint16_t kinds[3] = {EDITORIAL_CALL_REPLY, CHANNELS_CALL_REPLY, ASSIST_CALL_REPLY};
    for (uint32_t index = 0; index < 3u; index++) {
        const posting_bench_record *record = posting_bench_first_kind(&args_bench, kinds[index]);
        if (record != NULL) return record;
    }
    return NULL;
}

static bool args_accepted(ctest_t *test, const args_call *call) {
    call_request request = {.ticket = {.conn = 9000u, .person = ARGS_OWNER, .tool = call->tool, .caller = 1u},
                            .starts = 1u, .address = {.system = 1u, .slot = call->slot},
                            .args_bytes = (uint32_t)strlen(call->args)};
    const posting_bench_record *record;
    call_reply reply;
    args_send(test, &(args_event){.kind = POSTING_FOREIGN_CALL_REQUEST_7, .head = &request,
                                  .head_bytes = sizeof request, .tail = call->args});
    record = args_reply();
    if (record == NULL || record->head.len < sizeof reply) return false;
    memcpy(&reply, record->payload, sizeof reply);
    return reply.is_error == 0;
}

static void t_posting_args_every_accepted_name_is_served(ctest_t *test) {
    args_open_with_owner(test);
    for (uint32_t index = 0; index < ARGS_CALLS; index++) {
        const args_call *call = &ARGS_OWNER_CALLS[index];
        bool accepted = args_accepted(test, call);
        if (!accepted) fprintf(stderr, "refused: %s\n", call->args);
        CHECK(test, accepted);
        CHECK(test, posting_args_kit_served(call->slot, call->tool, call->args));
    }
}

static bool args_name_used(uint16_t slot, uint16_t tool, core_str_t name) {
    char wanted[64];
    int length = snprintf(wanted, sizeof wanted, "\"%.*s\":", (int)name.len, name.ptr);
    if (length <= 0 || (size_t)length >= sizeof wanted) return false;
    for (uint32_t index = 0; index < ARGS_CALLS; index++) {
        const args_call *call = &ARGS_OWNER_CALLS[index];
        if (call->slot == slot && call->tool == tool && strstr(call->args, wanted) != NULL) return true;
    }
    return false;
}

static void t_posting_args_every_served_name_is_accepted(ctest_t *test) {
    for (uint32_t index = 0; index < ARGS_CALLS; index++) {
        const args_call *call = &ARGS_OWNER_CALLS[index];
        const json_value_t *root = NULL;
        const json_value_t *named;
        core_arena_t arena;
        size_t offset = 0;
        CHECK(test, core_arena_init(&arena, args_arena, sizeof args_arena));
        CHECK_EQ_I64(test, json_parse(&arena, core_str_from_cstr(posting_args_kit_schema(call->slot, call->tool)), NULL,
                                      (json_output_t){&root, &offset}), JSON_OK);
        named = json_obj_get(root, core_str_from_cstr("properties"));
        CHECK(test, json_len(named) > 0);
        for (size_t key = 0; key < json_len(named); key++) {
            CHECK(test, args_name_used(call->slot, call->tool, json_key_at(named, key)));
        }
    }
}

CTEST_SUITE("posting_args_served",
            {"every_accepted_name_is_served", t_posting_args_every_accepted_name_is_served},
            {"every_served_name_is_accepted", t_posting_args_every_served_name_is_accepted})
