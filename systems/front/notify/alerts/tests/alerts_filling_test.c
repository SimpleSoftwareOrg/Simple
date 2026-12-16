#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/alerts/tests/alerts_bench.h"

enum { TABLE = 9, PLACES = 2048, MORE_PLACES = 4096, FIRST_SPARE = 7 };

static const char title[] = "Notifications 80% full";

static notify_raise raise_of(uint32_t places, uint16_t table, uint8_t percent) {
    notify_filling filling = {.places = places, .table = table, .percent = percent};
    notify_raise raise = {.kind = NOTIFY_KIND_TABLE_FILLING, .title_bytes = sizeof title - 1u};
    memcpy(raise.subject, &filling, sizeof raise.subject);
    return raise;
}

static uint16_t answer_to(const notify_raise *raise) {
    if (alerts_bench_deliver(NOTIFY_RAISE, raise, sizeof *raise, title) != EVTEST_OK) return 0;
    return alerts_bench_count() == 1u ? alerts_bench_kind(0) : 0u;
}

static uint32_t count_after(const notify_raise *raise) {
    if (answer_to(raise) != NOTIFY_OPENED) return 0;
    if (evtest_kit_fold_outputs(alerts_bench_kit()) != EVTEST_OK) return 0;
    return alerts_count(alerts_bench_list());
}

static void t_the_subject_has_these_bytes(ctest_t *test) {
    static const uint8_t bytes[NOTIFY_SUBJECT_BYTES] = {0x00, 0x08, 0x01, 0x02, 0x09, 0x03, 95};
    notify_filling filling;
    CHECK(test, alerts_filling_of(bytes, &filling));
    CHECK_EQ_U64(test, filling.places, 0x02010800);
    CHECK_EQ_U64(test, filling.table, 0x0309);
    CHECK_EQ_U64(test, filling.percent, 95);
    CHECK_EQ_U64(test, NOTIFY_KIND_TABLE_FILLING, 0x0B01);
    CHECK(test, alerts_kind_words(NOTIFY_KIND_TABLE_FILLING).len == strlen("table filling up"));
}

static void t_only_80_and_95_percent_are_raised(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    for (uint32_t percent = 0; percent <= UINT8_MAX; percent++) {
        notify_raise raise = raise_of(PLACES, TABLE, (uint8_t)percent);
        bool good = percent == 80u || percent == 95u;
        CHECK_EQ_U64(test, answer_to(&raise), good ? NOTIFY_OPENED : NOTIFY_REJECTED);
    }
}

static void t_a_raise_without_table_or_places_is_rejected(ctest_t *test) {
    notify_raise no_table = raise_of(PLACES, 0, 80);
    notify_raise no_places = raise_of(0, TABLE, 80);
    notify_raise largest = raise_of(UINT32_MAX, UINT16_MAX, 95);
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, answer_to(&no_table), NOTIFY_REJECTED);
    CHECK_EQ_U64(test, answer_to(&no_places), NOTIFY_REJECTED);
    CHECK_EQ_U64(test, answer_to(&largest), NOTIFY_OPENED);
}

static void t_each_spare_byte_must_be_zero(ctest_t *test) {
    CHECK(test, alerts_bench_open());
    for (uint32_t place = FIRST_SPARE; place < NOTIFY_SUBJECT_BYTES; place++) {
        notify_raise raise = raise_of(PLACES, TABLE, 80);
        raise.subject[place] = 1;
        CHECK_EQ_U64(test, answer_to(&raise), NOTIFY_REJECTED);
    }
}

static void t_a_table_warns_once_per_level_and_again_at_a_new_size(ctest_t *test) {
    notify_raise low = raise_of(PLACES, TABLE, 80);
    notify_raise high = raise_of(PLACES, TABLE, 95);
    notify_raise larger = raise_of(MORE_PLACES, TABLE, 80);
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON};
    CHECK(test, alerts_bench_open());
    CHECK_EQ_U64(test, count_after(&low), 1);
    CHECK_EQ_I64(test, alerts_bench_mark(&mark, true), EVTEST_OK);
    CHECK_EQ_U64(test, count_after(&low), 1);
    CHECK_EQ_U64(test, alerts_open_count(alerts_bench_list()), 0);
    CHECK_EQ_U64(test, count_after(&high), 2);
    CHECK_EQ_U64(test, count_after(&larger), 3);
}

CTEST_SUITE("alerts_filling", {"the_subject_has_these_bytes", t_the_subject_has_these_bytes},
            {"only_80_and_95_percent_are_raised", t_only_80_and_95_percent_are_raised},
            {"a_raise_without_table_or_places_is_rejected", t_a_raise_without_table_or_places_is_rejected},
            {"each_spare_byte_must_be_zero", t_each_spare_byte_must_be_zero},
            {"a_table_warns_once_per_level_and_again_at_a_new_size",
             t_a_table_warns_once_per_level_and_again_at_a_new_size})
