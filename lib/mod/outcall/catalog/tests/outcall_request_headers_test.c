#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { OHEADERS_PAYLOAD_CAP = 65792 };

static unsigned char oheaders_payload[OHEADERS_PAYLOAD_CAP];

static outcall_request_headers oheaders_fixed(uint16_t method, uint16_t host, uint32_t body) {
    outcall_request_headers fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.starts = 2;
    fixed.go_seq = 9;
    fixed.budget_ms = 5000;
    fixed.answer_max = 4096;
    fixed.method_bytes = method;
    fixed.host_bytes = host;
    fixed.body_bytes = body;
    return fixed;
}

static uint32_t oheaders_tail(const outcall_request_headers *fixed) {
    uint32_t tail = (uint32_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
    tail += (uint32_t)fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    tail += fixed->header_name_bytes_1 + fixed->header_name_bytes_2 + fixed->header_name_bytes_3 + fixed->header_name_bytes_4;
    tail += fixed->header_value_bytes_1 + fixed->header_value_bytes_2 + fixed->header_value_bytes_3 + fixed->header_value_bytes_4;
    return tail;
}

static uint32_t oheaders_build(const outcall_request_headers *fixed) {
    uint32_t tail = oheaders_tail(fixed);
    memset(oheaders_payload, 0, sizeof oheaders_payload);
    memcpy(oheaders_payload, fixed, sizeof *fixed);
    memset(oheaders_payload + sizeof *fixed, 'x', tail);
    return (uint32_t)sizeof *fixed + tail;
}

static outcall_answered_headers oheaders_answered(uint8_t outcome) {
    outcall_answered_headers fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.go_seq = 9;
    fixed.status = 200;
    fixed.outcome = outcome;
    return fixed;
}

static uint32_t oheaders_finish_answered(const outcall_answered_headers *fixed) {
    memset(oheaders_payload, 0, sizeof oheaders_payload);
    memcpy(oheaders_payload, fixed, sizeof *fixed);
    return (uint32_t)sizeof *fixed;
}

static evcat_validity oheaders_verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, oheaders_payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry, oheaders_payload, length) : layout;
}

static void t_request_headers_sizes_and_bounds_fit_the_event_limit(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(outcall_request_headers), 80);
    CHECK_EQ_U64(test, sizeof(outcall_answered_headers), 104);
    CHECK_EQ_U64(test, OUTCALL_HEADER_COUNT_MAX, 4);
    CHECK_EQ_U64(test, OUTCALL_HEADER_NAME_MAX, 40);
    CHECK_EQ_U64(test, OUTCALL_HEADER_VALUE_MAX, 128);
    CHECK_EQ_U64(test, OUTCALL_HEADER_TEMPLATE_MAX, 256);
    CHECK_EQ_U64(test, OUTCALL_HEADERS_OUTCOME_MAX, 11);
    CHECK_EQ_U64(test, OUTCALL_REQUEST_HEADERS_TAIL_MAX, 65424);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&outcall_request_headers_entry), 65536);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&outcall_answered_headers_entry), 65536);
    CHECK_EQ_I64(test, outcall_request_headers_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, outcall_answered_headers_entry.border, EV_EXTERNAL);
    CHECK_EQ_STR(test, outcall_request_headers_entry.name, "outcall.request_headers");
    CHECK_EQ_STR(test, outcall_answered_headers_entry.name, "outcall.answered_headers");
}

static void t_request_headers_min_and_max_payloads_validate(ctest_t *test) {
    outcall_request_headers fixed = oheaders_fixed(1, 1, 0);
    uint32_t length = oheaders_build(&fixed);
    CHECK_EQ_U64(test, length, 82);
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_headers_entry, oheaders_payload, 79), EVCAT_SHORT);
    fixed = oheaders_fixed(16, 253, 65280 - 16 - 253);
    fixed.header_count = 4;
    for (uint8_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        fixed.header_secret[index] = 1;
    }
    fixed.header_name_bytes_1 = 40;
    fixed.header_name_bytes_2 = 40;
    fixed.header_name_bytes_3 = 40;
    fixed.header_name_bytes_4 = 40;
    fixed.header_value_bytes_1 = 256;
    fixed.header_value_bytes_2 = 256;
    fixed.header_value_bytes_3 = 256;
    fixed.header_value_bytes_4 = 256;
    fixed.body_bytes = OUTCALL_REQUEST_HEADERS_TAIL_MAX - 16 - 253 - 160 - 1024;
    length = oheaders_build(&fixed);
    CHECK_EQ_U64(test, length, OUTCALL_REQUEST_HEADERS_BYTES + OUTCALL_REQUEST_HEADERS_TAIL_MAX);
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_headers_entry, oheaders_payload, length + 1), EVCAT_LONG);
}

static void t_request_headers_fields_and_reserved_are_bounded(ctest_t *test) {
    outcall_request_headers fixed = oheaders_fixed(4, 11, 8);
    fixed.header_count = 4;
    fixed.header_secret[0] = 1;
    fixed.header_name_bytes_1 = 40;
    fixed.header_name_bytes_4 = 1;
    fixed.header_value_bytes_1 = 256;
    fixed.header_value_bytes_4 = 1;
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, oheaders_build(&fixed)), EVCAT_VALID);
    fixed.header_count = 5;
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, oheaders_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.header_count = 1;
    fixed.header_secret[0] = 2;
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, oheaders_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.header_secret[0] = 1;
    fixed.header_name_bytes_1 = 41;
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, oheaders_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.header_name_bytes_1 = 1;
    fixed.header_value_bytes_1 = 257;
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_request_headers_entry, oheaders_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.header_value_bytes_1 = 1;
    fixed.reserved[0] = 1;
    CHECK_EQ_I64(test, evcat_layout(&outcall_request_headers_entry, oheaders_payload, oheaders_build(&fixed)), EVCAT_NOT_ZERO);
}

static void t_answered_headers_accepts_outcome_eleven_and_refuses_twelve(ctest_t *test) {
    outcall_answered_headers fixed = oheaders_answered(11);
    uint32_t length = oheaders_finish_answered(&fixed);
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_answered_headers_entry, length), EVCAT_VALID);
    fixed.outcome = 12;
    length = oheaders_finish_answered(&fixed);
    CHECK_EQ_I64(test, oheaders_verdict(&outcall_answered_headers_entry, length), EVCAT_OUT_OF_RANGE);
    fixed.outcome = 0;
    fixed.reserved[0] = 1;
    length = oheaders_finish_answered(&fixed);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_headers_entry, oheaders_payload, length), EVCAT_NOT_ZERO);
}

static void t_header_tail_parts_come_after_the_body_and_in_slot_order(ctest_t *test) {
    static const char *const order[] = {"method_bytes", "host_bytes", "path_bytes", "type_bytes", "auth_bytes",
        "capture_bytes", "body_bytes", "header_name_bytes_1", "header_name_bytes_2", "header_name_bytes_3",
        "header_name_bytes_4", "header_value_bytes_1", "header_value_bytes_2", "header_value_bytes_3",
        "header_value_bytes_4"};
    size_t next = 0;
    for (size_t index = 0; index < outcall_request_headers_entry.field_count; index++) {
        if (outcall_request_headers_entry.fields[index].role != EV_TAIL_PART) continue;
        CHECK(test, next < sizeof order / sizeof order[0]);
        if (next < sizeof order / sizeof order[0]) {
            CHECK_EQ_STR(test, outcall_request_headers_entry.fields[index].name, order[next]);
        }
        next++;
    }
    CHECK_EQ_U64(test, next, sizeof order / sizeof order[0]);
}

CTEST_SUITE("outcall_request_headers",
    {"request_headers_sizes_and_bounds_fit_the_event_limit", t_request_headers_sizes_and_bounds_fit_the_event_limit},
    {"request_headers_min_and_max_payloads_validate", t_request_headers_min_and_max_payloads_validate},
    {"request_headers_fields_and_reserved_are_bounded", t_request_headers_fields_and_reserved_are_bounded},
    {"answered_headers_accepts_outcome_eleven_and_refuses_twelve",
     t_answered_headers_accepts_outcome_eleven_and_refuses_twelve},
    {"header_tail_parts_come_after_the_body_and_in_slot_order",
     t_header_tail_parts_come_after_the_body_and_in_slot_order})
