#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

static posting_bench address_bench;
static unsigned char address_buf[2048];

static void address_hex(const uint8_t bytes[16], char out[33]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < 16u; index++) {
        out[index * 2u] = digits[(bytes[index] >> 4) & 0x0Fu];
        out[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    out[32] = '\0';
}

static evstep_rc address_answer_service(uint16_t service, const char *body) {
    outcall_answered answer;
    uint64_t go_seq = e2e_latest_go_seq(&address_bench, service);
    size_t body_len = strlen(body);
    size_t raw = sizeof answer + body_len;
    uint32_t total = 0;
    if (go_seq == 0u) return EVSTEP_ARG;
    memset(&answer, 0, sizeof answer);
    answer.go_seq = go_seq;
    answer.status = 200u;
    answer.outcome = 0u;
    answer.exchanged = 1u;
    memcpy(&answer.body_bytes, &body_len, sizeof answer.body_bytes);
    memcpy(address_buf, &answer, sizeof answer);
    memcpy(address_buf + sizeof answer, body, body_len);
    memcpy(&total, &raw, sizeof total);
    return posting_bench_step(&address_bench, CHANNELS_OUTCALL_ANSWERED, address_buf, total);
}

static bool address_records_contain(const char *needle) {
    size_t len = strlen(needle);
    for (uint32_t index = 0; index < address_bench.record_count; index++) {
        const posting_bench_record *record = &address_bench.records[index];
        if (record->head.kind != EDITORIAL_CALL_REPLY || record->head.len < CALL_REPLY_BYTES) continue;
        const unsigned char *bytes = record->payload + CALL_REPLY_BYTES;
        uint32_t count = record->head.len - CALL_REPLY_BYTES;
        for (uint32_t pos = 0; pos + len <= count; pos++) {
            if (memcmp(bytes + pos, needle, len) == 0) return true;
        }
    }
    return false;
}

static evstep_rc address_route_ids(uint8_t channel, const char *account, const char *location) {
    editorial_route_ids_set req;
    size_t account_len = strlen(account);
    size_t location_len = strlen(location);
    uint8_t account_bytes = 0;
    uint8_t location_bytes = 0;
    size_t raw = sizeof req + account_len + location_len;
    uint32_t total = 0;
    memset(&req, 0, sizeof req);
    memcpy(&account_bytes, &account_len, sizeof account_bytes);
    memcpy(&location_bytes, &location_len, sizeof location_bytes);
    req.channel = channel;
    req.id_count = 2u;
    req.kinds[0] = EDITORIAL_ROUTE_ID_ACCOUNT;
    req.kinds[1] = EDITORIAL_ROUTE_ID_LOCATION;
    req.len_0 = account_bytes;
    req.len_1 = location_bytes;
    memcpy(address_buf, &req, sizeof req);
    memcpy(address_buf + sizeof req, account, account_len);
    memcpy(address_buf + sizeof req + account_len, location, location_len);
    memcpy(&total, &raw, sizeof total);
    return posting_bench_step(&address_bench, EDITORIAL_ROUTE_IDS_SET, address_buf, total);
}

static evstep_rc address_zone(void) {
    editorial_rule_zone_set zone;
    memset(&zone, 0, sizeof zone);
    return posting_bench_step(&address_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
}

static evstep_rc address_event_name(uint32_t num, const char *title) {
    calendar_put_name event;
    size_t title_len = strlen(title);
    uint16_t title_bytes = 0;
    size_t raw = sizeof event + title_len;
    uint32_t total = 0;
    memset(&event, 0, sizeof event);
    posting_bench_id(event.event_id, 0x20u, num);
    memcpy(&title_bytes, &title_len, sizeof title_bytes);
    event.text_bytes = title_bytes;
    memcpy(address_buf, &event, sizeof event);
    memcpy(address_buf + sizeof event, title, title_len);
    memcpy(&total, &raw, sizeof total);
    return posting_bench_routed(&address_bench, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, address_buf, total);
}

static evstep_rc address_event_core(uint32_t num) {
    calendar_event_set event;
    memset(&event, 0, sizeof event);
    posting_bench_id(event.event_id, 0x20u, num);
    event.start_utc = POSTING_BENCH_START_UTC + 7200;
    event.end_utc = POSTING_BENCH_START_UTC + 18000;
    event.brand = 1u;
    event.status = 1u;
    event.kind = 0u;
    return posting_bench_routed(&address_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void address_seed_roles(ctest_t *test) {
    editorial_posting_editor_set reader = {.person = 10u, .role = 1u};
    editorial_posting_editor_set editor = {.person = 20u, .role = 2u};
    editorial_posting_approver_set approver = {.person = 30u, .enabled = 1u};
    CHECK_EQ_I64(test, posting_bench_step(&address_bench, EDITORIAL_POSTING_EDITOR_SET, &reader, sizeof reader),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&address_bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&address_bench, EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver),
                 EVSTEP_DONE);
}

static void address_where_has(ctest_t *test, const uint8_t event_id[16], const char *needle) {
    call_request request;
    char hex[33];
    char args[80];
    size_t args_len;
    size_t raw;
    uint32_t total = 0;
    address_hex(event_id, hex);
    (void)snprintf(args, sizeof args, "{\"event_id\":\"%s\"}", hex);
    args_len = strlen(args);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){.conn = 9000u, .person = 10u, .tool = POSTING_TOOL_WHERE, .caller = 1u};
    request.starts = 1u;
    request.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    request.args_bytes = (uint32_t)args_len;
    memcpy(address_buf, &request, sizeof request);
    memcpy(address_buf + sizeof request, args, args_len);
    raw = sizeof request + args_len;
    memcpy(&total, &raw, sizeof total);
    CHECK_EQ_I64(test, posting_bench_routed(&address_bench, POSTING_FOREIGN_CALL_REQUEST_7,
                                            address_buf, total), EVSTEP_DONE);
    CHECK(test, address_records_contain(needle));
}

static void address_gbp_publish(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 3u, .mode = 1u, .outcome_class = 1u, .service = 3u, .flags = 16u};
    e2e_post_spec spec = {.num = 1u, .channel = 3u, .mode = 1u, .text = "Winter band tonight",
                          .due_utc = POSTING_BENCH_START_UTC + 50};
    static const char body[] =
        "{\"name\":\"accounts/100001/locations/200002/localPosts/p1\",\"state\":\"LIVE\","
        "\"searchUrl\":\"https://search.example/post/1\"}";
    e2e_answer_spec answer = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = body};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    CHECK_EQ_I64(test, e2e_set_channel(&address_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, address_route_ids(3u, "100001", "200002"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&address_bench, 3u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, address_zone(), EVSTEP_DONE);
    CHECK_EQ_I64(test, address_event_name(1u, "Winter Show"), EVSTEP_DONE);
    CHECK_EQ_I64(test, address_event_core(1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_schedule_to_due(&address_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&address_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&address_bench, &answer), EVSTEP_DONE);
    e2e_drain_editorial(&address_bench, 3u);
    e2e_pub_id_of(1u, 1u, 3u, pub_id);
    record = publications_by_id(posting_bench_pubs(&address_bench), pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&address_bench), record),
                            core_str_from_cstr("p1")));
    CHECK(test, core_str_eq(publications_url(posting_bench_pubs(&address_bench), record),
                            core_str_from_cstr("https://search.example/post/1")));
}

static void address_instagram_setup(ctest_t *test) {
    e2e_chan_spec chan = {.channel = 5u, .mode = 1u, .outcome_class = 1u, .service = 5u, .flags = 8u};
    CHECK_EQ_I64(test, e2e_set_channel(&address_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&address_bench, 5u, 7u, "17841400000000001"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_base(&address_bench, "https://media.example.test/"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&address_bench, 5u, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_seed_event_image(&address_bench, 2u, "poster",
                                            "https://media.example.test/poster.jpg"), EVSTEP_DONE);
}

static void address_instagram_publish(ctest_t *test) {
    e2e_post_spec spec = {.num = 2u, .channel = 5u, .mode = 1u, .has_image = 1u, .text = "Photo caption",
                          .variant = "poster", .due_utc = POSTING_BENCH_START_UTC + 50};
    e2e_answer_spec quota = {.status = 200u, .outcome = 0u, .exchanged = 1u,
                             .body = "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}"};
    e2e_answer_spec container = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"id\":\"ctr_1\"}"};
    e2e_answer_spec media = {.status = 200u, .outcome = 0u, .exchanged = 1u, .body = "{\"id\":\"med_2\"}"};
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    CHECK_EQ_I64(test, e2e_schedule_to_due(&address_bench, &spec), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&address_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&address_bench, &quota), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&address_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&address_bench, &container), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&address_bench, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_answer_latest_go(&address_bench, &media), EVSTEP_DONE);
    e2e_drain_editorial(&address_bench, 4u);
    e2e_pub_id_of(2u, 1u, 5u, pub_id);
    record = publications_by_id(posting_bench_pubs(&address_bench), pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->state, 3u);
    CHECK(test, core_str_eq(publications_remote_id(posting_bench_pubs(&address_bench), record),
                            core_str_from_cstr("med_2")));
    CHECK_EQ_U64(test, record->confirmed, 0u);
    CHECK_EQ_U64(test, publications_url(posting_bench_pubs(&address_bench), record).len, 0u);
}

static void address_instagram_readback(ctest_t *test) {
    static const char check_body[] =
        "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Photo caption\","
        "\"timestamp\":\"2027-01-15T12:00:00+0000\",\"permalink\":\"https://example.invalid/p/2\"}]}";
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    const publications_record *record;
    CHECK_EQ_I64(test, e2e_tick_kind(&address_bench, CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(&address_bench, 601u), EVSTEP_DONE);
    CHECK_EQ_I64(test, address_answer_service(5u, check_body), EVSTEP_DONE);
    e2e_drain_editorial(&address_bench, 2u);
    e2e_pub_id_of(2u, 1u, 5u, pub_id);
    record = publications_by_id(posting_bench_pubs(&address_bench), pub_id);
    CHECK(test, record != NULL);
    CHECK_EQ_U64(test, record->state, 3u);
    CHECK_EQ_U64(test, record->confirmed, 1u);
    CHECK(test, core_str_eq(publications_url(posting_bench_pubs(&address_bench), record),
                            core_str_from_cstr("https://example.invalid/p/2")));
    posting_bench_id(event_id, 0x20u, 2u);
    address_where_has(test, event_id, "address=https://example.invalid/p/2");
}

static void t_posting_address_live_and_readback(ctest_t *test) {
    ev_started started = {.starts = 1u};
    uint8_t gbp_event[EDITORIAL_ID_BYTES];
    CHECK(test, e2e_open(&address_bench));
    CHECK_EQ_I64(test, posting_bench_step(&address_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    address_seed_roles(test);
    address_gbp_publish(test);
    posting_bench_id(gbp_event, 0x20u, 1u);
    address_where_has(test, gbp_event, "address=https://search.example/post/1");
    address_instagram_setup(test);
    address_instagram_publish(test);
    address_instagram_readback(test);
}

CTEST_SUITE("posting_address_system",
            {"posting_address_live_and_readback", t_posting_address_live_and_readback})
