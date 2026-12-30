#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { PULL_EVERY_S = 600, SIX_HOURS_S = 21600, LISTED = 3 };

typedef struct content_row {
    const char *text;
    const char *price;
    bool listed;
} content_row;

typedef struct content_puts {
    uint32_t texts, tickets, images;
} content_puts;

static const char prefix[] = "c0c1c2c3-d0d1-4e0e-9f0f-00000000";
static const char base_url[] = "https://media.club.example/events/";
static content_row nights[LISTED];
static outcall_result last;

static void put_night(size_t index) {
    d1_parse_fx_put("{\"id\":\"");
    d1_parse_fx_put(fx_numbered_id(prefix, index + 1u));
    d1_parse_fx_put("\",\"djs\":\"DJ Alpha, DJ Beta\",\"description_en\":\"");
    d1_parse_fx_put(nights[index].text);
    d1_parse_fx_put("\",\"dress_code\":\"Dark\",\"tickets\":\"[{\\\"name\\\":\\\"Early\\\",\\\"sort_order\\\":1,\\\"price\\\":");
    d1_parse_fx_put(nights[index].price);
    d1_parse_fx_put("}]\",\"images\":\"[{\\\"variant\\\":\\\"square\\\",\\\"storage_path\\\":\\\"a.webp\\\"}]\"}");
}

static bool pull(int64_t seconds) {
    d1_arg_page arg;
    const char *between = "";
    memset(&arg, 0, sizeof arg);
    d1_parse_bench_later(seconds);
    fx_doc_start();
    d1_parse_fx_put("{\"success\":true,\"result\":[{\"success\":true,\"results\":[");
    for (size_t index = 0; index < LISTED; index++) {
        if (!nights[index].listed) continue;
        d1_parse_fx_put(between);
        put_night(index);
        between = ",";
    }
    d1_parse_fx_put("]}]}");
    if (d1_parse_bench_call(D1_OP_EVENT_CONTENT, &arg, BENCH_HTTP_OK, d1_parse_fx_doc()) != OUTCALL_OUTCOME_OK) return false;
    return bench_result(&last);
}

static bool put_are(content_puts expected) {
    return d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT) == expected.texts &&
           d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS) == expected.tickets &&
           d1_parse_bench_count(OUTSIDE_FOREIGN_CALENDAR_PUT_IMAGES) == expected.images;
}

static bool pull_puts(int64_t seconds, content_puts expected) { return pull(seconds) && put_are(expected); }

static bool put_is_of(uint16_t kind, size_t index) {
    uint8_t ident[D1_ID_BYTES];
    uint32_t length = 0;
    const unsigned char *record = d1_parse_bench_record(kind, 0, &length, NULL);
    fx_id(fx_numbered_id(prefix, index + 1u), ident);
    return record != NULL && length >= D1_ID_BYTES && memcmp(record, ident, D1_ID_BYTES) == 0;
}

static bool settled(void) {
    static _Alignas(8) unsigned char record[sizeof(d1_image_base_set) + sizeof base_url];
    d1_image_base_set fixed = {.url_len = sizeof base_url - 1u};
    uint32_t bytes = (uint32_t)(sizeof fixed + sizeof base_url - 1u);
    for (size_t index = 0; index < LISTED; index++) nights[index] = (content_row){"Night", "1500", true};
    memcpy(record, &fixed, sizeof fixed);
    memcpy(record + sizeof fixed, base_url, sizeof base_url - 1u);
    if (!d1_parse_bench_open() || d1_parse_bench_fold(D1_IMAGE_BASE_SET, record, bytes, true) != EVTEST_OK) return false;
    return pull_puts(0, (content_puts){LISTED, LISTED, LISTED});
}

static void t_a_pull_without_changes_adds_no_row_and_stays_on_record(ctest_t *test) {
    outcall_result first;
    CHECK(test, settled());
    first = last;
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
    CHECK_EQ_U64(test, d1_parse_bench_count(D1_OUTCALL_RESULT), 1);
    CHECK(test, last.go_seq > first.go_seq);
    CHECK_EQ_U64(test, last.commands, first.commands);
    CHECK_EQ_MEM(test, last.done_arg, sizeof last.done_arg, first.done_arg, sizeof first.done_arg);
}

static void t_one_changed_text_adds_exactly_that_one(ctest_t *test) {
    CHECK(test, settled());
    nights[1].text = "Late night";
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){1, 0, 0}));
    CHECK(test, put_is_of(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, 1));
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
}

static void t_one_changed_ticket_adds_exactly_that_one(ctest_t *test) {
    CHECK(test, settled());
    nights[2].price = "1700";
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 1, 0}));
    CHECK(test, put_is_of(OUTSIDE_FOREIGN_CALENDAR_PUT_TICKETS, 2));
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
}

static void t_a_text_changed_away_and_back_is_put_both_times(ctest_t *test) {
    CHECK(test, settled());
    nights[0].text = "Late night";
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){1, 0, 0}));
    nights[0].text = "Night";
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){1, 0, 0}));
}

static void t_a_returning_row_is_put_only_if_venue_dropped_the_event(ctest_t *test) {
    calendar_drop_event gone;
    CHECK(test, settled());
    nights[1].listed = false;
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
    nights[1].listed = true;
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
    fx_id(fx_numbered_id(prefix, 2), gone.event_id);
    CHECK_EQ_I64(test, d1_parse_bench_fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_REMOVED, &gone, sizeof gone, true), EVTEST_OK);
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){LISTED, LISTED, LISTED}));
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
}

static void t_the_first_pull_after_a_start_puts_only_what_changed(ctest_t *test) {
    CHECK(test, settled());
    CHECK(test, d1_parse_bench_restart());
    nights[2].text = "Changed while stopped";
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){1, 0, 0}));
    CHECK(test, put_is_of(OUTSIDE_FOREIGN_CALENDAR_PUT_CONTENT, 2));
}

static void t_everything_is_put_every_six_hours_and_after_a_requested_sync(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    CHECK(test, settled());
    CHECK(test, pull_puts(SIX_HOURS_S - 1, (content_puts){0, 0, 0}));
    CHECK(test, pull_puts(1, (content_puts){LISTED, LISTED, LISTED}));
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
    CHECK_EQ_I64(test, d1_parse_bench_fold(BENCH_RUN_WANTED, &wanted, sizeof wanted, true), EVTEST_OK);
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){LISTED, LISTED, LISTED}));
    CHECK(test, pull_puts(PULL_EVERY_S, (content_puts){0, 0, 0}));
}

CTEST_SUITE("d1_parse_unchanged",
            {"a_pull_without_changes_adds_no_row_and_stays_on_record",
             t_a_pull_without_changes_adds_no_row_and_stays_on_record},
            {"one_changed_text_adds_exactly_that_one", t_one_changed_text_adds_exactly_that_one},
            {"one_changed_ticket_adds_exactly_that_one", t_one_changed_ticket_adds_exactly_that_one},
            {"a_text_changed_away_and_back_is_put_both_times", t_a_text_changed_away_and_back_is_put_both_times},
            {"a_returning_row_is_put_only_if_venue_dropped_the_event",
             t_a_returning_row_is_put_only_if_venue_dropped_the_event},
            {"the_first_pull_after_a_start_puts_only_what_changed", t_the_first_pull_after_a_start_puts_only_what_changed},
            {"everything_is_put_every_six_hours_and_after_a_requested_sync",
             t_everything_is_put_every_six_hours_and_after_a_requested_sync})
