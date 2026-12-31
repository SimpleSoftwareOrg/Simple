#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

static const char base_url[] = "https://media.club.example/events/";
static char big_text[9000];
static char json_room[90000];

static bool set_image_base(const char *url) {
    static _Alignas(8) unsigned char record[sizeof(d1_image_base_set) + D1_IMAGE_BASE_MAX];
    size_t len = strlen(url);
    d1_image_base_set fixed = {.url_len = (uint16_t)len};
    memset(record, 0, sizeof record);
    memcpy(record, &fixed, sizeof fixed);
    if (len > 0u) memcpy(record + sizeof fixed, url, len);
    return d1_parse_bench_fold(D1_IMAGE_BASE_SET, record, (uint32_t)(sizeof fixed + len), true) == EVTEST_OK;
}

static bool pull_content(core_str_t body, bool as_blob, outcall_result *result) {
    d1_arg_page arg;
    d1_parse_bench_forget();
    memset(&arg, 0, sizeof arg);
    if (d1_parse_bench_go(D1_OP_EVENT_CONTENT, &arg) == 0u) return false;
    if ((as_blob ? d1_parse_bench_answer_blob(BENCH_HTTP_OK, body) : d1_parse_bench_answer(BENCH_HTTP_OK, body)) !=
        EVTEST_OK) {
        return false;
    }
    return bench_result(result);
}

static bool first_put(uint16_t kind, void *out, uint32_t fixed, uint32_t *length) {
    const unsigned char *record = d1_parse_bench_record(kind, 0, length, NULL);
    if (record == NULL || *length < fixed) return false;
    memcpy(out, record, fixed);
    return true;
}

static size_t append_text(size_t pos, const char *text, size_t len) {
    memcpy(json_room + pos, text, len);
    return pos + len;
}

static size_t append_cstr(size_t pos, const char *text) {
    return append_text(pos, text, strlen(text));
}

static size_t build_blob_page(size_t rows) {
    size_t pos = append_cstr(0, "{\"success\":true,\"result\":[{\"success\":true,\"results\":[");
    memset(big_text, 'b', 8192);
    for (size_t row = 0; row < rows; row++) {
        const char *mid = row == 0u ? "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"description_bg\":\""
                                    : ",{\"id\":\"11111111-2222-4333-8444-000000000002\",\"description_bg\":\"";
        pos = append_cstr(pos, mid);
        pos = append_text(pos, big_text, 8192);
        pos = append_cstr(pos, "\",\"description_en\":\"");
        pos = append_text(pos, big_text, 4096);
        pos = append_cstr(pos, "\"}");
    }
    return append_cstr(pos, "]}]}");
}

static const char cold_first_doc[] =
    "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
    "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"djs\":\"DJ Alpha, DJ Beta\","
    "\"description_en\":\"Night one\",\"description_bg\":\"Нощ едно\","
    "\"short_description_en\":\"Short one\",\"short_description_bg\":\"Кратко\","
    "\"dress_code\":\"Dark\",\"dress_code_bg\":\"Тъмно\","
    "\"tickets\":\"[{\\\"name\\\":\\\"Early\\\",\\\"name_en\\\":null,\\\"name_bg\\\":\\\"Ранен\\\","
    "\\\"price\\\":1500,\\\"sort_order\\\":1,\\\"per_person\\\":1}]\","
    "\"images\":\"[{\\\"variant\\\":\\\"portrait\\\",\\\"storage_path\\\":\\\"one.webp\\\",\\\"sort_order\\\":0}]\"},"
    "{\"id\":\"11111111-2222-4333-8444-000000000002\",\"djs\":\"DJ Gamma\","
    "\"description_en\":\"Series default\",\"description_bg\":null,\"short_description_en\":null,"
    "\"short_description_bg\":null,\"dress_code\":null,\"dress_code_bg\":null,\"tickets\":null,\"images\":null}]}]}";

static const char cold_second_doc[] =
    "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
    "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"djs\":\"DJ Alpha\","
    "\"description_en\":\"Updated night\",\"description_bg\":\"Нощ едно\","
    "\"short_description_en\":\"Short one\",\"short_description_bg\":\"Кратко\","
    "\"dress_code\":\"Dark\",\"dress_code_bg\":\"Тъмно\",\"tickets\":null,"
    "\"images\":\"[{\\\"variant\\\":\\\"square\\\",\\\"storage_path\\\":\\\"two.webp\\\",\\\"sort_order\\\":0}]\"}]}]}";

static void t_cold_pull_fills_several_events_and_handles_updates(ctest_t *test) {
    outcall_result result;
    calendar_put_content put;
    uint32_t length = 0;
    CHECK(test, d1_parse_bench_open() && set_image_base(base_url));
    CHECK(test, pull_content(fx_text(cold_first_doc), false, &result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT), 2);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS), 2);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES), 2);
    CHECK(test, pull_content(fx_text(cold_second_doc), false, &result));
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, &put, sizeof put, &length));
    CHECK_EQ_U64(test, length, sizeof put + 71u);
    CHECK_EQ_U64(test, put.description_en_bytes, 13);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES), 1);
}

static void t_missing_and_malformed_fields_mirror_the_rest(ctest_t *test) {
    outcall_result result;
    calendar_put_content put;
    calendar_put_tickets tick_put;
    calendar_put_images img_put;
    uint32_t length = 0;
    const char *doc =
        "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
        "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"djs\":123,\"description_en\":\"Good\","
        "\"description_bg\":{\"bad\":1},\"short_description_en\":null,\"dress_code\":\"Neat\","
        "\"tickets\":\"not-json\",\"images\":\"[{\\\"variant\\\":\\\"ok\\\",\\\"storage_path\\\":\\\"p.webp\\\"},"
        "{\\\"variant\\\":\\\"BAD\\\",\\\"storage_path\\\":\\\"q.webp\\\"}]\"},"
        "{\"id\":\"not-a-uuid\",\"description_en\":\"Skip\"}]}]}";
    CHECK(test, d1_parse_bench_open() && set_image_base(base_url));
    CHECK(test, pull_content(fx_text(doc), false, &result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT), 1);
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, &put, sizeof put, &length));
    CHECK_EQ_U64(test, put.cut_fields, 5);
    CHECK_EQ_U64(test, put.description_en_bytes, 4);
    CHECK_EQ_U64(test, put.dress_code_bytes, 4);
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS, &tick_put, sizeof tick_put, &length));
    CHECK_EQ_U64(test, tick_put.count, 0);
    CHECK_EQ_U64(test, tick_put.cut, 1);
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES, &img_put, sizeof img_put, &length));
    CHECK_EQ_U64(test, img_put.count, 1);
    CHECK_EQ_U64(test, img_put.cut, 1);
}

static void t_text_one_byte_over_bound_is_cut_and_flagged(ctest_t *test) {
    outcall_result result;
    calendar_put_content put;
    uint32_t length = 0;
    size_t used = append_cstr(0, "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
                                 "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"description_bg\":\"");
    memset(big_text, 'a', 8193);
    used = append_text(used, big_text, 8193);
    used = append_cstr(used, "\"}]}]}");
    CHECK(test, d1_parse_bench_open() && set_image_base(base_url));
    CHECK(test, pull_content((core_str_t){json_room, used}, false, &result));
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, &put, sizeof put, &length));
    CHECK_EQ_U64(test, put.description_bg_bytes, 8192);
    CHECK_EQ_U64(test, put.cut_fields, 4);
}

static void t_no_base_or_http_base_sends_no_images(ctest_t *test) {
    outcall_result result;
    const char *doc =
        "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
        "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"description_en\":\"Still mirrors\","
        "\"tickets\":\"[{\\\"name\\\":\\\"Door\\\",\\\"price\\\":2000,\\\"sort_order\\\":0,\\\"per_person\\\":1}]\","
        "\"images\":\"[{\\\"variant\\\":\\\"square\\\",\\\"storage_path\\\":\\\"a.webp\\\"}]\"}]}]}";
    CHECK(test, d1_parse_bench_open());
    CHECK(test, pull_content(fx_text(doc), false, &result));
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT), 1);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS), 1);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES), 0);
    CHECK(test, d1_parse_bench_open() && set_image_base("http://media.club.example/events/"));
    CHECK(test, pull_content(fx_text(doc), false, &result));
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT), 1);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS), 1);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES), 0);
}

static void t_blob_page_above_inline_size_walks_and_parses_completely(ctest_t *test) {
    outcall_result result;
    d1_arg_page arg;
    size_t body_len = build_blob_page(6);
    CHECK(test, body_len > 65400u);
    CHECK(test, d1_parse_bench_open() && set_image_base(base_url));
    memset(&arg, 0, sizeof arg);
    CHECK(test, d1_parse_bench_go(D1_OP_EVENT_CONTENT, &arg) != 0u);
    CHECK_EQ_I64(test, d1_parse_bench_answer_blob(BENCH_HTTP_OK, (core_str_t){json_room, body_len}), EVTEST_OK);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT), 5);
    CHECK_EQ_U64(test, bench_ticks_until_result(4), 1);
    CHECK(test, bench_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT), 6);
}

static void check_one_bad_text(ctest_t *test, const char *key, uint16_t bit) {
    outcall_result result;
    calendar_put_content put;
    uint32_t length = 0;
    size_t pos = append_cstr(0, "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
                                "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"");
    pos = append_cstr(pos, key);
    pos = append_cstr(pos, "\":123");
    if (strcmp(key, "dress_code") != 0) pos = append_cstr(pos, ",\"dress_code\":\"Neat\"");
    else pos = append_cstr(pos, ",\"description_en\":\"Good\"");
    pos = append_cstr(pos, "}]}]}");
    CHECK(test, pull_content((core_str_t){json_room, pos}, false, &result));
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, &put, sizeof put, &length));
    CHECK_EQ_U64(test, put.cut_fields, bit);
    CHECK_EQ_U64(test, strcmp(key, "dress_code") != 0 ? put.dress_code_bytes : put.description_en_bytes, 4);
}

static void t_each_text_field_malformed_alone_mirrors_the_rest(ctest_t *test) {
    static const char *const keys[7] = {"djs", "description_en", "description_bg", "short_description_en",
                                        "short_description_bg", "dress_code", "dress_code_bg"};
    CHECK(test, d1_parse_bench_open() && set_image_base(base_url));
    for (uint16_t index = 0; index < 7u; index++) {
        check_one_bad_text(test, keys[index], (uint16_t)(1u << index));
    }
}

static size_t build_seventeen_row(void) {
    size_t pos = append_cstr(0, "{\"success\":true,\"result\":[{\"success\":true,\"results\":["
                                "{\"id\":\"11111111-2222-4333-8444-000000000001\",\"tickets\":\"[");
    for (uint32_t index = 0; index < 17u; index++) {
        pos = append_cstr(pos, index == 0u ? "{\\\"price\\\":100}" : ",{\\\"price\\\":100}");
    }
    pos = append_cstr(pos, "]\",\"images\":\"[");
    for (uint32_t index = 0; index < 17u; index++) {
        pos = append_cstr(pos, index == 0u ? "{\\\"variant\\\":\\\"square\\\",\\\"storage_path\\\":\\\"a.webp\\\"}"
                                           : ",{\\\"variant\\\":\\\"square\\\",\\\"storage_path\\\":\\\"a.webp\\\"}");
    }
    return append_cstr(pos, "]\"}]}]}");
}

static void t_seventeen_tickets_and_images_cap_at_sixteen_with_cut(ctest_t *test) {
    outcall_result result;
    calendar_put_tickets tick_put;
    calendar_put_images img_put;
    uint32_t length = 0;
    size_t used = build_seventeen_row();
    CHECK(test, d1_parse_bench_open() && set_image_base(base_url));
    CHECK(test, pull_content((core_str_t){json_room, used}, false, &result));
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS, &tick_put, sizeof tick_put, &length));
    CHECK_EQ_U64(test, tick_put.count, 16);
    CHECK_EQ_U64(test, tick_put.cut, 1);
    CHECK(test, first_put(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES, &img_put, sizeof img_put, &length));
    CHECK_EQ_U64(test, img_put.count, 16);
    CHECK_EQ_U64(test, img_put.cut, 1);
}

CTEST_SUITE("d1_parse_content",
            {"cold_pull_fills_several_events_and_handles_updates",
             t_cold_pull_fills_several_events_and_handles_updates},
            {"missing_and_malformed_fields_mirror_the_rest", t_missing_and_malformed_fields_mirror_the_rest},
            {"each_text_field_malformed_alone_mirrors_the_rest",
             t_each_text_field_malformed_alone_mirrors_the_rest},
            {"seventeen_tickets_and_images_cap_at_sixteen_with_cut",
             t_seventeen_tickets_and_images_cap_at_sixteen_with_cut},
            {"text_one_byte_over_bound_is_cut_and_flagged", t_text_one_byte_over_bound_is_cut_and_flagged},
            {"no_base_or_http_base_sends_no_images", t_no_base_or_http_base_sends_no_images},
            {"blob_page_above_inline_size_walks_and_parses_completely",
             t_blob_page_above_inline_size_walks_and_parses_completely})
