#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_doc/icash_doc.h"

static icash_doc_reader reader;
static icash_doc_survey survey;

static bool surveyed(const char *body) {
    return icash_doc_read_survey(&reader, core_str_from_cstr(body), &survey);
}

static jpull_kind_t first_value(const char *body) {
    if (!icash_doc_open(&reader, core_str_from_cstr(body)) || icash_doc_next(&reader) != JP_BEGIN_ARR) return JP_ERROR;
    return icash_doc_next(&reader);
}

static void t_a_reason_turns_control_bytes_into_spaces(ctest_t *test) {
    char reason[ICASH_REASON_BYTES];
    core_str_t raw = {"a\tb\x7f" "c\x01", 6};
    CHECK_EQ_U64(test, icash_doc_reason(raw, reason), 6);
    CHECK(test, memcmp(reason, "a b c ", 7) == 0);
}

static void t_a_long_reason_is_cut_on_a_character(ctest_t *test) {
    char reason[ICASH_REASON_BYTES];
    char raw[ICASH_REASON_BYTES + 1];
    memset(raw, 'x', sizeof raw);
    CHECK_EQ_U64(test, icash_doc_reason((core_str_t){raw, sizeof raw}, reason), ICASH_REASON_BYTES);
    raw[ICASH_REASON_BYTES - 1] = '\xD0';
    raw[ICASH_REASON_BYTES] = '\x91';
    CHECK_EQ_U64(test, icash_doc_reason((core_str_t){raw, sizeof raw}, reason), ICASH_REASON_BYTES - 1);
    CHECK_EQ_U64(test, (unsigned char)reason[ICASH_REASON_BYTES - 1], 0);
    CHECK_EQ_U64(test, icash_doc_reason((core_str_t){NULL, 0}, reason), 0);
}

static void t_only_control_bytes_and_delete_become_spaces(ctest_t *test) {
    char reason[ICASH_REASON_BYTES];
    uint32_t wrong = 0;
    for (uint32_t value = 0; value < 256; value++) {
        unsigned char byte = (unsigned char)value;
        char raw;
        memcpy(&raw, &byte, 1);
        if (icash_doc_reason((core_str_t){&raw, 1}, reason) != 1) wrong++;
        if (reason[0] != (value < 32 || value == 127 ? ' ' : raw)) wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_a_message_has_one_of_six_classes(ctest_t *test) {
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Session expired")), ICASH_DOC_MESSAGE_SESSION_LOST);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Missing value for ses")), ICASH_DOC_MESSAGE_SESSION_LOST);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Access denied for you")), ICASH_DOC_MESSAGE_ACCESS_DENIED);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Authentication Error")), ICASH_DOC_MESSAGE_ACCESS_DENIED);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Bad signature or nonce")), ICASH_DOC_MESSAGE_BAD_SIGNATURE);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("sort must be in list a, b")), ICASH_DOC_MESSAGE_SORT_REFUSED);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Wrong value for OperationID")), ICASH_DOC_MESSAGE_NO_SUCH_OPERATION);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("Session expired.")), ICASH_DOC_MESSAGE_OTHER);
    CHECK_EQ_U64(test, icash_doc_message_class(core_str_from_cstr("")), ICASH_DOC_MESSAGE_OTHER);
}

static void t_a_survey_takes_status_message_and_data(ctest_t *test) {
    CHECK(test, surveyed("{\"data\":{\"Data\":[{\"a\":1}],\"TotalRecords\":\"7\"},\"status\":1}"));
    CHECK_EQ_U64(test, survey.status, ICASH_DOC_STATUS_ONE);
    CHECK_EQ_U64(test, survey.data, ICASH_DOC_SHAPE_OBJECT);
    CHECK_EQ_U64(test, survey.list, ICASH_DOC_SHAPE_ARRAY);
    CHECK_EQ_U64(test, survey.total_ok, 1);
    CHECK_EQ_U64(test, survey.total, 7);
    CHECK(test, surveyed("{\"status\":\"0\",\"error_message\":\"Session expired\",\"data\":null}"));
    CHECK_EQ_U64(test, survey.status, ICASH_DOC_STATUS_ZERO);
    CHECK_EQ_U64(test, survey.message, ICASH_DOC_MESSAGE_SESSION_LOST);
    CHECK_EQ_U64(test, survey.reason_len, 15);
    CHECK_EQ_U64(test, survey.data, ICASH_DOC_SHAPE_OTHER);
    CHECK_EQ_U64(test, survey.total_ok, 0);
}

static void t_a_survey_takes_ids_and_the_mode(ctest_t *test) {
    CHECK(test, surveyed("{\"status\":1,\"data\":{\"SaleItemID\":5,\"SaleItemGroupID\":\"9\",\"mode\":\"created\"}}"));
    CHECK_EQ_U64(test, survey.sale_item_id, 5);
    CHECK_EQ_U64(test, survey.group_id, 9);
    CHECK_EQ_U64(test, survey.mode, ICASH_DOC_MODE_CREATED);
    CHECK(test, surveyed("{\"status\":2,\"data\":{\"SaleItemID\":0,\"SaleItemGroupID\":2147483648,\"mode\":\"updated\"}}"));
    CHECK_EQ_U64(test, survey.status, ICASH_DOC_STATUS_BAD);
    CHECK_EQ_U64(test, survey.sale_item_id, 0);
    CHECK_EQ_U64(test, survey.group_id, 0);
    CHECK_EQ_U64(test, survey.mode, ICASH_DOC_MODE_UPDATED);
    CHECK(test, surveyed("{\"data\":{\"mode\":3}}"));
    CHECK_EQ_U64(test, survey.status, ICASH_DOC_STATUS_MISSING);
    CHECK_EQ_U64(test, survey.mode, ICASH_DOC_MODE_OTHER);
}

static void t_a_survey_refuses_what_is_not_one_document(ctest_t *test) {
    CHECK(test, !surveyed(""));
    CHECK(test, !surveyed("[]"));
    CHECK(test, !surveyed("{\"status\":1} {}"));
    CHECK(test, !surveyed("{\"status\":1,\"status\":1}"));
    CHECK(test, !surveyed("{\"data\":{\"mode\":\"created\",\"mode\":\"created\"}}"));
    CHECK(test, !surveyed("{\"status\":1,\"data\":{\"Data\":["));
    CHECK(test, surveyed("{\"more\":1,\"more\":[{}],\"status\":1}"));
    CHECK(test, !icash_doc_read_survey(&reader, (core_str_t){NULL, 3}, &survey));
}

static int64_t number_in(const char *body, bool zero_ok) {
    uint32_t value = 99;
    return icash_doc_u32(&reader, first_value(body), zero_ok, &value) ? (int64_t)value : -1;
}

static int64_t cents_in(const char *body) {
    int64_t cents = 0;
    return icash_doc_cents(&reader, first_value(body), &cents) ? cents : INT64_MIN;
}

static void t_a_number_may_be_a_text(ctest_t *test) {
    CHECK_EQ_I64(test, number_in("[\"12\"]", false), 12);
    CHECK_EQ_I64(test, number_in("[0]", false), -1);
    CHECK_EQ_I64(test, number_in("[0]", true), 0);
    CHECK_EQ_I64(test, number_in("[null]", false), -1);
    CHECK_EQ_I64(test, number_in("[null]", true), 0);
    CHECK_EQ_I64(test, number_in("[4294967295]", true), UINT32_MAX);
    CHECK_EQ_I64(test, number_in("[4294967296]", true), -1);
    CHECK_EQ_I64(test, number_in("[-1]", true), -1);
    CHECK_EQ_I64(test, cents_in("[\"-1.005\"]"), -101);
    CHECK_EQ_I64(test, cents_in("[2.5]"), 250);
    CHECK_EQ_I64(test, cents_in("[null]"), INT64_MIN);
    CHECK_EQ_I64(test, cents_in("[true]"), INT64_MIN);
}

static int64_t units_in(const char *body) {
    int64_t units = 0;
    return icash_doc_units(&reader, first_value(body), &units) ? units : INT64_MIN;
}

static void t_a_quantity_has_five_places(ctest_t *test) {
    CHECK_EQ_I64(test, units_in("[\"0.02500\"]"), 2500);
    CHECK_EQ_I64(test, units_in("[-2]"), -200000);
    CHECK_EQ_I64(test, units_in("[null]"), INT64_MIN);
    CHECK_EQ_I64(test, units_in("[\"\"]"), INT64_MIN);
}

static bool resumed_at(const char *body, const char *rest) {
    size_t offset = strlen(body) - strlen(rest);
    if (!icash_doc_resume(&reader, core_str_from_cstr(body), (uint32_t)offset)) return false;
    for (uint32_t opened = 0; opened < 5; opened++) {
        if (icash_doc_next(&reader) == JP_BEGIN_ARR) return true;
    }
    return false;
}

static void t_a_list_goes_on_at_an_element(ctest_t *test) {
    const char *body = "{\"data\":{\"Data\":[{\"a\":1}, \n {\"b\":2}]},\"status\":1}";
    const char *rest = "{\"b\":2}]},\"status\":1}";
    CHECK(test, resumed_at(body, rest));
    CHECK(test, icash_doc_next(&reader) == JP_BEGIN_OBJ);
    CHECK_EQ_U64(test, reader.token.offset, icash_doc_prefix_bytes());
    CHECK(test, icash_doc_next(&reader) == JP_KEY && icash_doc_text_is(reader.token.text, "b"));
    CHECK(test, icash_doc_next(&reader) == JP_NUMBER && icash_doc_next(&reader) == JP_END_OBJ);
    CHECK(test, icash_doc_next(&reader) == JP_END_ARR);
}

static void t_a_list_goes_on_only_after_a_comma(ctest_t *test) {
    const char *body = "{\"data\":{\"Data\":[{\"a\":1},{\"b\":2}]}}";
    core_str_t whole = core_str_from_cstr(body);
    CHECK(test, !resumed_at(body, "{\"a\":1},{\"b\":2}]}}"));
    CHECK(test, !resumed_at(body, ",{\"b\":2}]}}"));
    CHECK(test, !icash_doc_resume(&reader, whole, 1));
    CHECK(test, !icash_doc_resume(&reader, whole, (uint32_t)whole.len));
    CHECK(test, !icash_doc_resume(&reader, (core_str_t){NULL, 90}, 30));
    CHECK(test, icash_doc_open(&reader, core_str_from_cstr("[")));
    CHECK(test, icash_doc_next(&reader) == JP_BEGIN_ARR && icash_doc_next(&reader) == JP_ERROR);
}

static void t_a_text_is_not_a_number_and_blank_is_empty_or_null(ctest_t *test) {
    core_str_t text;
    CHECK(test, icash_doc_string(&reader, first_value("[\"ab\"]"), &text) && icash_doc_text_is(text, "ab"));
    CHECK(test, !icash_doc_string(&reader, first_value("[1]"), &text));
    CHECK(test, icash_doc_blank(&reader, first_value("[null]")));
    CHECK(test, icash_doc_blank(&reader, first_value("[\"\"]")));
    CHECK(test, !icash_doc_blank(&reader, first_value("[0]")));
    CHECK(test, icash_doc_zero(&reader, first_value("[0]")));
    CHECK(test, icash_doc_zero(&reader, first_value("[\"0\"]")));
    CHECK(test, !icash_doc_zero(&reader, first_value("[\"\"]")));
}

static void t_a_skip_passes_over_one_whole_value(ctest_t *test) {
    CHECK(test, icash_doc_skip(&reader, first_value("[{\"a\":[1,{}]},8]")));
    CHECK(test, icash_doc_next(&reader) == JP_NUMBER);
    CHECK(test, icash_doc_text_is(reader.token.text, "8"));
    CHECK(test, !icash_doc_skip(&reader, first_value("[]")));
    CHECK(test, !icash_doc_skip(&reader, first_value("[{\"a\":[1")));
}

CTEST_SUITE("icash_doc", {"a_reason_turns_control_bytes_into_spaces", t_a_reason_turns_control_bytes_into_spaces},
            {"a_long_reason_is_cut_on_a_character", t_a_long_reason_is_cut_on_a_character},
            {"only_control_bytes_and_delete_become_spaces", t_only_control_bytes_and_delete_become_spaces},
            {"a_message_has_one_of_six_classes", t_a_message_has_one_of_six_classes},
            {"a_survey_takes_status_message_and_data", t_a_survey_takes_status_message_and_data},
            {"a_survey_takes_ids_and_the_mode", t_a_survey_takes_ids_and_the_mode},
            {"a_survey_refuses_what_is_not_one_document", t_a_survey_refuses_what_is_not_one_document},
            {"a_number_may_be_a_text", t_a_number_may_be_a_text},
            {"a_quantity_has_five_places", t_a_quantity_has_five_places},
            {"a_list_goes_on_at_an_element", t_a_list_goes_on_at_an_element},
            {"a_list_goes_on_only_after_a_comma", t_a_list_goes_on_only_after_a_comma},
            {"a_text_is_not_a_number_and_blank_is_empty_or_null", t_a_text_is_not_a_number_and_blank_is_empty_or_null},
            {"a_skip_passes_over_one_whole_value", t_a_skip_passes_over_one_whole_value})
