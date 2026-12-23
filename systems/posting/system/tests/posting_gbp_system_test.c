#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { GBP_SYSTEM_EVENT = 31, GBP_SYSTEM_ROOM = 256 };

static posting_bench gbp_system_bench;
static _Alignas(8) unsigned char gbp_system_room[GBP_SYSTEM_ROOM];

static evstep_rc gbp_system_route_ids(void) {
    static const char values[] = "100001200002https://www.example.test/events/";
    editorial_route_ids_set ids = {.channel = 3, .id_count = 3, .len_0 = 6, .len_1 = 6, .len_2 = 32};
    ids.kinds[0] = EDITORIAL_ROUTE_ID_ACCOUNT;
    ids.kinds[1] = EDITORIAL_ROUTE_ID_LOCATION;
    ids.kinds[2] = EDITORIAL_ROUTE_ID_OTHER;
    memcpy(gbp_system_room, &ids, sizeof ids);
    memcpy(gbp_system_room + sizeof ids, values, 44);
    return posting_bench_step(&gbp_system_bench, EDITORIAL_ROUTE_IDS_SET, gbp_system_room, (uint32_t)sizeof ids + 44u);
}

static evstep_rc gbp_system_text(uint16_t kind, const char *text) {
    calendar_put_name event = {0};
    size_t len = strlen(text);
    if (len > CALENDAR_TEXT_MAX) return EVSTEP_ARG;
    posting_bench_id(event.event_id, 0x20u, GBP_SYSTEM_EVENT);
    memcpy(&event.text_bytes, &len, sizeof event.text_bytes);
    memcpy(gbp_system_room, &event, sizeof event);
    memcpy(gbp_system_room + sizeof event, text, len);
    return posting_bench_routed(&gbp_system_bench, kind, gbp_system_room, (uint32_t)sizeof event + event.text_bytes);
}

static void gbp_system_calendar(ctest_t *test) {
    calendar_event_set event = {.start_utc = POSTING_BENCH_START_UTC + 7200, .end_utc = POSTING_BENCH_START_UTC + 14400,
                                .brand = 1, .status = 1};
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    posting_bench_id(event.event_id, 0x20u, GBP_SYSTEM_EVENT);
    CHECK_EQ_I64(test, posting_bench_step(&gbp_system_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_routed(&gbp_system_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, gbp_system_text(POSTING_FOREIGN_CALENDAR_EVENT_NAMED, "Winter Show"), EVSTEP_DONE);
    CHECK_EQ_I64(test, gbp_system_text(POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, "winter-show-01-15"), EVSTEP_DONE);
}

static void gbp_system_due(ctest_t *test, uint8_t parts) {
    e2e_chan_spec chan = {.channel = 3u, .mode = 1u, .outcome_class = 1u, .service = 3u, .flags = 0u};
    e2e_post_spec spec = {.num = GBP_SYSTEM_EVENT, .channel = 3u, .mode = 1u, .text = "",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    const editorial_route_form_set form = {.route_id = E2E_PLAIN_RULES + 3u, .channel = 3u, .enabled = 1u, .parts = parts};
    CHECK(test, e2e_open(&gbp_system_bench));
    CHECK_EQ_I64(test, e2e_set_channel(&gbp_system_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&gbp_system_bench, EDITORIAL_ROUTE_FORM_SET, &form, sizeof form), EVSTEP_DONE);
    CHECK_EQ_I64(test, gbp_system_route_ids(), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&gbp_system_bench, 3u, 1u), EVSTEP_DONE);
    gbp_system_calendar(test);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&gbp_system_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&gbp_system_bench, 1u), EVSTEP_DONE);
}

static void t_approved_post_with_no_text_goes_out_with_its_event_button(ctest_t *test) {
    gbp_system_due(test, 0u);
    CHECK_EQ_U64(test, e2e_count_token_calls(&gbp_system_bench), 1u);
    CHECK_EQ_U64(test, e2e_area_count_kind(&gbp_system_bench, CHANNELS_OUTCALL_REQUEST), 2u);
    CHECK(test, e2e_area_has_request_text(&gbp_system_bench,
                                          "\"url\":\"https://www.example.test/events/winter-show-01-15/\""));
    CHECK(test, e2e_area_has_request_text(&gbp_system_bench, "\"title\":\"Winter Show\""));
    CHECK(test, !e2e_area_has_request_text(&gbp_system_bench, "summary\":"));
}

static void t_a_post_emptied_on_a_route_that_writes_text_is_not_sent(ctest_t *test) {
    gbp_system_due(test, EDITORIAL_FORM_PART_TITLE | EDITORIAL_FORM_PART_DATE);
    CHECK_EQ_U64(test, e2e_area_count_kind(&gbp_system_bench, CHANNELS_OUTCALL_REQUEST), 0u);
}

CTEST_SUITE("posting_gbp_system",
            {"approved_post_with_no_text_goes_out_with_its_event_button",
             t_approved_post_with_no_text_goes_out_with_its_event_button},
            {"a_post_emptied_on_a_route_that_writes_text_is_not_sent",
             t_a_post_emptied_on_a_route_that_writes_text_is_not_sent})
