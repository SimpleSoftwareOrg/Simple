#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

static char content_sql_room[5008];

static bool contains_word(core_str_t text, const char *word) {
    size_t len = strlen(word);
    if (len == 0u || text.len < len) return false;
    for (size_t pos = 0; pos + len <= text.len; pos++) {
        if (memcmp(text.ptr + pos, word, len) == 0) return true;
    }
    return false;
}

static bool has_write_verb(core_str_t body) {
    return contains_word(body, "INSERT ") || contains_word(body, "UPDATE ") || contains_word(body, "DELETE ");
}

static void t_content_pull_builds_with_blob_and_pages_by_id(ctest_t *test) {
    core_str_t sql = fx_sql_event_content_join(content_sql_room);
    d1_arg_page arg;
    bench_sent sent;
    CHECK(test, sql.ptr != NULL);
    CHECK(test, d1_request_bench_open());
    memset(&arg, 0, sizeof arg);
    CHECK(test, d1_request_bench_built(D1_OP_EVENT_CONTENT, &arg, &sent));
    CHECK_EQ_U64(test, sent.fixed.to_blob, 1);
    CHECK(test, bench_body_is(&sent, sql.ptr, "\"\""));
    arg.page = 1;
    d1_request_fx_id(fx_event_b, arg.after_row);
    CHECK(test, d1_request_bench_built(D1_OP_EVENT_CONTENT, &arg, &sent));
    CHECK(test, bench_body_is(&sent, sql.ptr, "\"11111111-2222-4333-8444-000000000002\""));
    CHECK(test, sent.body.len <= 16384u);
}

static void t_content_sql_guards_json_bounds_fallback_and_upcoming_only(ctest_t *test) {
    static const char *const terms[14] = {
        "CASE WHEN json_valid(data)THEN data END",
        "substr(json_extract(p.d,'$.djs'),1,1025)",
        "substr(json_extract(p.d,'$.description_en'),1,4097)",
        "substr(json_extract(p.d,'$.description_bg'),1,8193)",
        "substr(json_extract(p.d,'$.short_description_en'),1,513)",
        "substr(json_extract(p.d,'$.short_description_bg'),1,1025)",
        "substr(json_extract(p.d,'$.dress_code'),1,257)",
        "substr(json_extract(p.d,'$.dress_code_bg'),1,513)",
        "LIMIT 17",
        "LIMIT 5",
        "default_description_en",
        "series_ticket_type",
        "event_series_image",
        "datetime('now')"};
    core_str_t sql = fx_sql_event_content_join(content_sql_room);
    CHECK(test, sql.ptr != NULL);
    for (size_t index = 0; index < 14u; index++) {
        CHECK(test, contains_word(sql, terms[index]));
    }
}

static void t_no_query_outside_reservation_pushes_writes_to_the_website(ctest_t *test) {
    const uint16_t reads[6] = {D1_OP_RESV_CHANGED, D1_OP_RESV_ALL, D1_OP_EVENTS, D1_OP_SERIES, D1_OP_EVENT_CONTENT, 0};
    d1_arg_page page;
    d1_arg_changed changed;
    bench_sent sent;
    CHECK(test, d1_request_bench_open());
    memset(&page, 0, sizeof page);
    memset(&changed, 0, sizeof changed);
    for (size_t index = 0; reads[index] != 0; index++) {
        const void *arg = reads[index] == D1_OP_RESV_CHANGED ? (const void *)&changed : (const void *)&page;
        CHECK(test, d1_request_bench_built(reads[index], arg, &sent));
        CHECK(test, !has_write_verb(sent.body));
    }
    CHECK(test, !has_write_verb(fx_str(fx_sql_missing)));
    CHECK(test, !has_write_verb(fx_str(fx_sql_check)));
    CHECK(test, !has_write_verb(fx_sql_event_content_join(content_sql_room)));
}

CTEST_SUITE("d1_request_content",
            {"content_pull_builds_with_blob_and_pages_by_id", t_content_pull_builds_with_blob_and_pages_by_id},
            {"content_sql_guards_json_bounds_fallback_and_upcoming_only",
             t_content_sql_guards_json_bounds_fallback_and_upcoming_only},
            {"no_query_outside_reservation_pushes_writes_to_the_website",
             t_no_query_outside_reservation_pushes_writes_to_the_website})
