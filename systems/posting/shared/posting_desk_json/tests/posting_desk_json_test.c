#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char pdj_test_out[8192];
static char pdj_test_long[8178];
static char pdj_test_note[256];

static void t_pdj_builds_all_fields_and_checks_empty(ctest_t *test) {
    posting_desk_json_ticket tickets[2] = {
        {.name = core_str_from_cstr("Guest"), .price = 0, .per_couple = 0},
        {.name = {NULL, 0}, .price = 1505, .per_couple = 1},
    };
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Night Show"),
        .short_text = core_str_from_cstr("Short"),
        .body_text = core_str_from_cstr("Body \"1\"\nLine\t2\\3"),
        .lineup = core_str_from_cstr("DJ One"),
        .dress_code = core_str_from_cstr("Neat"),
        .tickets = tickets,
        .ticket_count = 2u,
        .has_start_local = 1u,
        .has_end_local = 1u,
        .start_local = {.year = 2027u, .month = 1u, .day = 16u, .hour = 21u, .minute = 30u},
        .end_local = {.year = 2027u, .month = 1u, .day = 17u, .hour = 3u, .minute = 30u},
    };
    posting_desk_json_result res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    static const char expected[] =
        "{\"title\":\"Night Show\",\"short_text\":\"Short\",\"body_text\":\"Body \\\"1\\\"\\nLine\\t2\\\\3\","
        "\"event_date\":\"2027-01-16\",\"event_time\":\"21:30-03:30\","
        "\"lineup\":\"DJ One\",\"dress_code\":\"Neat\","
        "\"ticket_note\":\"Guest: free\\nticket: 15.05 EUR (per couple)\"}";
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 8u);
    CHECK(test, res.first_field == NULL);
    CHECK_EQ_MEM(test, pdj_test_out, res.bytes, expected, sizeof expected - 1u);
}

static void t_pdj_first_field_and_total_count(ctest_t *test) {
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Clean"),
        .body_text = core_str_from_cstr("Cafe \xC3\xA9"),
        .lineup = core_str_from_cstr("DJ \xE2\x82\xAC"),
    };
    posting_desk_json_result res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    size_t nlen;
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 2u);
    CHECK_EQ_STR(test, res.first_field, "body_text");
    nlen = posting_desk_json_format_wait_note(&res, 0u, pdj_test_note, sizeof pdj_test_note);
    CHECK_EQ_STR(test, pdj_test_note, "desk cannot type post (2 characters, first field body_text)");
    CHECK(test, nlen == strlen(pdj_test_note));
    fields.title = core_str_from_cstr("Caf\xC3\xA9");
    res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 3u);
    CHECK_EQ_STR(test, res.first_field, "title");
    (void)posting_desk_json_format_untypeable(1u, pdj_test_note, sizeof pdj_test_note);
    CHECK_EQ_STR(test, pdj_test_note, "bad_content: text not typeable (1 character)");
    (void)posting_desk_json_format_wait_note(NULL, 1u, pdj_test_note, sizeof pdj_test_note);
    CHECK_EQ_STR(test, pdj_test_note, "desk cannot take images (1 image)");
}

static void t_pdj_bound_8192_and_bad_args(ctest_t *test) {
    posting_desk_json_fields fields = {0};
    posting_desk_json_result res;
    memset(pdj_test_long, 'a', 8176u);
    fields.body_text = (core_str_t){pdj_test_long, 8176u};
    res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 8192u);
    pdj_test_long[8176] = 'b';
    fields.body_text = (core_str_t){pdj_test_long, 8177u};
    res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    CHECK_EQ_U64(test, res.status, 3u);
    (void)posting_desk_json_format_wait_note(&res, 0u, pdj_test_note, sizeof pdj_test_note);
    CHECK_EQ_STR(test, pdj_test_note, "desk field object exceeds 8192 bytes");
    CHECK_EQ_U64(test, posting_desk_json_build(NULL, pdj_test_out, sizeof pdj_test_out).status, 1u);
    CHECK_EQ_U64(test, posting_desk_json_build(&fields, NULL, sizeof pdj_test_out).status, 1u);
    CHECK_EQ_U64(test, posting_desk_json_build(&fields, pdj_test_out, 0u).status, 1u);
}

static void t_pdj_invalid_utf8_and_ticket_bounds(ctest_t *test) {
    posting_desk_json_ticket ticket = {.name = core_str_from_cstr("\xED\xA0\x80"), .price = 100};
    posting_desk_json_fields fields = {.tickets = &ticket, .ticket_count = 1u};
    posting_desk_json_result res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_STR(test, res.first_field, "ticket_note");
    CHECK_EQ_U64(test, res.untypeable_count, 3u);
    fields.ticket_count = 17u;
    res = posting_desk_json_build(&fields, pdj_test_out, sizeof pdj_test_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.field_count, 0u);
    CHECK_EQ_MEM(test, pdj_test_out, res.bytes, "{}", 2u);
}

CTEST_SUITE("posting_desk_json",
            {"builds_all_fields_and_checks_empty", t_pdj_builds_all_fields_and_checks_empty},
            {"first_field_and_total_count", t_pdj_first_field_and_total_count},
            {"bound_8192_and_bad_args", t_pdj_bound_8192_and_bad_args},
            {"invalid_utf8_and_ticket_bounds", t_pdj_invalid_utf8_and_ticket_bounds})
