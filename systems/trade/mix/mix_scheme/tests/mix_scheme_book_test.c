#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"
#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"

enum { SERIES = 7 };

static const mix_scheme_row pair_rows[2] = {{.who = "couple", .pos_id = LATE, .price_cents = MIX_SCHEME_ANY_PRICE, .visitors = 2},
                                       {.who = "one", .price_cents = 500, .visitors = 1}};
static const uint8_t series_id[MIX_SERIES_BYTES] = {SERIES};

static bool start(void) {
    return attend_reset(attend_menu("Door"));
}

static void t_the_newest_calendar_fact_stays_whatever_comes_last(ctest_t *test) {
    calendar_put_event_series old_link = {.event_id = {1}, .series_id = {9}};
    calendar_drop_event removal = {.event_id = {1}};
    CHECK(test, start() && attend_event(1, SERIES, NIGHT, "New name"));
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &old_link, sizeof old_link, 5));
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_REMOVED, &removal, sizeof removal, 9));
    CHECK_EQ_U64(test, attend_schemes()->events[0].series[0], SERIES);
    CHECK_EQ_U64(test, attend_schemes()->events[0].removed, 0);
    CHECK_EQ_I64(test, attend_schemes()->events[0].night, NIGHT);
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &old_link, sizeof old_link, 10));
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_REMOVED, &removal, sizeof removal, 10));
    CHECK_EQ_U64(test, attend_schemes()->events[0].series[0], 9);
    CHECK_EQ_U64(test, attend_schemes()->events[0].removed, 1);
    CHECK_EQ_U64(test, attend_schemes()->event_count, 1);
}

static void t_an_imported_fact_with_no_time_is_kept_and_is_the_oldest(ctest_t *test) {
    calendar_event_set core = {.event_id = {1}, .start_utc = 1768000000, .brand = 1, .status = 1};
    calendar_put_event_series link = {.event_id = {1}, .series_id = {SERIES}};
    CHECK(test, start());
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, INT64_MIN));
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, INT64_MIN));
    CHECK(test, attend_schemes()->events[0].night != 0);
    CHECK_EQ_U64(test, attend_schemes()->events[0].series[0], SERIES);
    link.series_id[0] = 9;
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, 5));
    link.series_id[0] = SERIES;
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, INT64_MIN));
    CHECK_EQ_U64(test, attend_schemes()->events[0].series[0], 9);
}

static void t_the_newest_start_on_or_before_the_night_holds(ctest_t *test) {
    CHECK(test, start() && attend_event(1, SERIES, NIGHT, "Night"));
    CHECK(test, attend_scheme(SERIES, 0, 0, pair_rows) && attend_scheme(SERIES, 0, NIGHT + 7, pair_rows));
    CHECK(test, attend_scheme(SERIES, 0, NIGHT + 14, NULL));
    CHECK_EQ_I64(test, mix_scheme_series_on(attend_schemes(), series_id, NIGHT)->key.from_night, 0);
    CHECK_EQ_I64(test, mix_scheme_series_on(attend_schemes(), series_id, NIGHT + 7)->key.from_night, NIGHT + 7);
    CHECK(test, mix_scheme_series_on(attend_schemes(), series_id, NIGHT + 14) == NULL);
    CHECK(test, attend_scheme(SERIES, 0, 0, NULL));
    CHECK_EQ_U64(test, attend_schemes()->scheme_count, 3);
    CHECK_EQ_U64(test, mix_scheme_on(attend_schemes(), NIGHT).source, MIX_SCHEME_NONE);
}

static void t_a_cancelled_or_removed_event_gives_no_scheme(ctest_t *test) {
    calendar_event_set cancelled = {.event_id = {1}, .brand = 1, .status = MIX_SCHEME_CANCELLED};
    CHECK(test, start() && attend_event(1, SERIES, NIGHT, "Night") && attend_scheme(SERIES, 0, 0, pair_rows));
    CHECK_EQ_U64(test, mix_scheme_on(attend_schemes(), NIGHT).source, MIX_SCHEME_OF_SERIES);
    cancelled.start_utc = 1768000000;
    CHECK(test, attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SET, &cancelled, sizeof cancelled, 30));
    CHECK_EQ_U64(test, mix_scheme_on(attend_schemes(), NIGHT).source, MIX_SCHEME_NONE);
}

static void t_product_rows_win_and_others_count_one(ctest_t *test) {
    mix_scheme_entry entry = {.key = {.count = 2}, .rows = {pair_rows[0], pair_rows[1]}};
    mix_scheme_visitors visitors = mix_scheme_count(&entry, LATE, 500);
    CHECK(test, visitors.found == 1 && visitors.low == 2 && visitors.high == 2);
    visitors = mix_scheme_count(&entry, EARLY, 500);
    CHECK(test, visitors.found == 1 && visitors.low == 1 && visitors.high == 1);
    visitors = mix_scheme_count(&entry, EARLY, 700);
    CHECK(test, visitors.found == 0 && visitors.low == 1 && visitors.high == 1);
}

static void t_the_full_table_refuses_a_new_scheme_and_counts_it(ctest_t *test) {
    CHECK(test, start());
    for (int32_t night = 0; night < MIX_SCHEME_SCHEMES; night++) CHECK(test, attend_scheme(0, NIGHT + night, 0, pair_rows));
    CHECK(test, !mix_scheme_has_room(attend_schemes(), &(mix_scheme_set){.night = NIGHT - 1}));
    CHECK(test, mix_scheme_has_room(attend_schemes(), &(mix_scheme_set){.night = NIGHT}));
    CHECK(test, attend_scheme(0, NIGHT - 1, 0, pair_rows));
    CHECK_EQ_U64(test, attend_schemes()->dropped, 1);
    CHECK_EQ_U64(test, attend_schemes()->scheme_count, MIX_SCHEME_SCHEMES);
}

CTEST_SUITE("mix_scheme_book",
            {"the_newest_calendar_fact_stays_whatever_comes_last", t_the_newest_calendar_fact_stays_whatever_comes_last},
            {"an_imported_fact_with_no_time_is_kept_and_is_the_oldest", t_an_imported_fact_with_no_time_is_kept_and_is_the_oldest},
            {"the_newest_start_on_or_before_the_night_holds", t_the_newest_start_on_or_before_the_night_holds},
            {"a_cancelled_or_removed_event_gives_no_scheme", t_a_cancelled_or_removed_event_gives_no_scheme},
            {"product_rows_win_and_others_count_one", t_product_rows_win_and_others_count_one},
            {"the_full_table_refuses_a_new_scheme_and_counts_it", t_the_full_table_refuses_a_new_scheme_and_counts_it})
