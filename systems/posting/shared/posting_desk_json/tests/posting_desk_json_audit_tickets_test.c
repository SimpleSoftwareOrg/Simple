#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_tickets_out[512];
static posting_desk_json_ticket posting_desk_json_audit_tickets_rows[17];

static void posting_desk_json_audit_tickets_fill_rows(void) {
    for (size_t idx = 0; idx < 17u; idx++) {
        posting_desk_json_audit_tickets_rows[idx].name = core_str_from_cstr("Row");
        posting_desk_json_audit_tickets_rows[idx].price = 0;
        posting_desk_json_audit_tickets_rows[idx].per_couple = 0u;
    }
}

static void posting_desk_json_audit_tickets_sixteen_kept(ctest_t *test) {
    posting_desk_json_fields fields = {.tickets = posting_desk_json_audit_tickets_rows, .ticket_count = 16u};
    posting_desk_json_result res;
    posting_desk_json_audit_tickets_fill_rows();
    memset(posting_desk_json_audit_tickets_out, 'Z', sizeof posting_desk_json_audit_tickets_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_tickets_out,
                                  sizeof posting_desk_json_audit_tickets_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_U64(test, res.bytes, 192u);
    CHECK(test, res.first_field == NULL);
    CHECK_EQ_MEM(test, posting_desk_json_audit_tickets_out, 16u, "{\"ticket_note\":\"", 16u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_tickets_out[16], (unsigned char)'R');
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_tickets_out[181], (unsigned char)'R');
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_tickets_out[190], (unsigned char)'"');
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_tickets_out[191], (unsigned char)'}');
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_tickets_out[192], 0x5Au);
}

static void posting_desk_json_audit_tickets_seventeen_dropped(ctest_t *test) {
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Show"),
        .tickets = posting_desk_json_audit_tickets_rows,
        .ticket_count = 17u,
    };
    static const char expected[] = "{\"title\":\"Show\"}";
    posting_desk_json_result res;
    posting_desk_json_audit_tickets_fill_rows();
    memset(posting_desk_json_audit_tickets_out, 'Z', sizeof posting_desk_json_audit_tickets_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_tickets_out,
                                  sizeof posting_desk_json_audit_tickets_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_U64(test, res.bytes, 16u);
    CHECK_EQ_MEM(test, posting_desk_json_audit_tickets_out, res.bytes, expected, sizeof expected - 1u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_tickets_out[16], 0x5Au);
}

static void posting_desk_json_audit_tickets_null_and_zero_dropped(ctest_t *test) {
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Show"),
        .tickets = posting_desk_json_audit_tickets_rows,
        .ticket_count = 0u,
    };
    posting_desk_json_result res;
    posting_desk_json_audit_tickets_fill_rows();
    res = posting_desk_json_build(&fields, posting_desk_json_audit_tickets_out,
                                  sizeof posting_desk_json_audit_tickets_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 16u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    fields.tickets = NULL;
    fields.ticket_count = 3u;
    res = posting_desk_json_build(&fields, posting_desk_json_audit_tickets_out,
                                  sizeof posting_desk_json_audit_tickets_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 16u);
    CHECK_EQ_U64(test, res.field_count, 1u);
}

CTEST_SUITE("posting_desk_json_audit_tickets",
            {"tickets_sixteen_kept", posting_desk_json_audit_tickets_sixteen_kept},
            {"tickets_seventeen_dropped", posting_desk_json_audit_tickets_seventeen_dropped},
            {"tickets_null_and_zero_dropped", posting_desk_json_audit_tickets_null_and_zero_dropped})
