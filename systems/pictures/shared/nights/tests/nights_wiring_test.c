#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

enum { WIRING_AREA = 65536, WIRING_JOURNAL = 65536, WIRING_TIME_US = 1000000 };

static _Alignas(8) unsigned char wiring_area[WIRING_AREA];
static _Alignas(8) unsigned char wiring_journal[WIRING_JOURNAL];
static _Alignas(8) unsigned char wiring_payload[1024];
static nights_state wiring_state;
static nights_state wiring_kept;
static evtest_kit wiring_kit;

static const ev_instance wiring_shared[] = {
    {.module = &nights_module, .state = &wiring_state, .state_bytes = sizeof wiring_state},
};

static const ev_subsystem wiring_subsystem = {.name = "sets", .catalog = &sets_catalog};

static evtest_rc wiring_open(void) {
    static evtest_config config;
    config = (evtest_config){.system_name = "pictures", .subsystem = &wiring_subsystem, .foreign = &pictures_foreign,
                             .shared = wiring_shared, .shared_count = 1, .module = "pictures.nights", .area = wiring_area,
                             .area_bytes = sizeof wiring_area, .system_number = 10};
    static evtest_kit_config extra;
    extra = (evtest_kit_config){.journal = wiring_journal, .journal_bytes = sizeof wiring_journal};
    memset(&wiring_kit, 0, sizeof wiring_kit);
    memset(&wiring_state, 0, sizeof wiring_state);
    return evtest_kit_open(&wiring_kit, &config, &extra, NULL);
}

static evtest_rc wiring_fold(uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char kept[1024];
    static evtest_event event;
    if (length > sizeof kept) return EVTEST_ARG;
    if (payload != NULL && length > 0u) memcpy(kept, payload, length);
    event = (evtest_event){.kind = kind, .len = length, .payload = payload != NULL ? kept : NULL, .time_us = WIRING_TIME_US, .stored = true};
    return evtest_kit_fold(&wiring_kit, &event);
}

static evtest_rc wiring_fold_tail(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail) {
    size_t length = strlen(tail);
    memcpy(wiring_payload, fixed, fixed_bytes);
    memcpy(wiring_payload + fixed_bytes, tail, length);
    return wiring_fold(kind, wiring_payload, fixed_bytes + (length & UINT32_MAX));
}

static void wiring_fold_calendar(ctest_t *test) {
    calendar_event_set event = {.start_utc = 1, .end_utc = 9999999999};
    calendar_put_name name = {.text_bytes = 5};
    calendar_event_content_set content = {.djs_bytes = 3};
    calendar_put_event_series series = {{0}, {0}};
    calendar_event_images_set images = {.count = 0};
    nights_bench_id(1, event.event_id);
    nights_bench_id(1, name.event_id);
    nights_bench_id(1, content.event_id);
    nights_bench_id(1, series.event_id);
    nights_bench_id(1, images.event_id);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold_tail(PICTURES_FOREIGN_CALENDAR_EVENT_NAMED, &name, sizeof name, "Night"), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold_tail(PICTURES_FOREIGN_CALENDAR_EVENT_CONTENT_SET, &content, sizeof content, "Ada"), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SERIES_SET, &series, sizeof series), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold_tail(PICTURES_FOREIGN_CALENDAR_EVENT_IMAGES_SET, &images, sizeof images, ""), EVTEST_OK);
}

static void wiring_fold_rest(ctest_t *test) {
    sets_ok_given given = {.number = 1, .person = 7, .set_count = 1};
    static sets_ok_record record;
    static unsigned char payload[sizeof(sets_ok_given) + sizeof(sets_ok_record)];
    clock_tick tick = {.at_s = 1};
    record = (sets_ok_record){.subject_kind = SETS_SUBJECT_NIGHT, .size_count = 1, .sizes = {SETS_SIZE_PORTRAIT}};
    nights_bench_id(1, record.subject);
    CHECK(test, nights_facts(nights_find(&wiring_state.book, record.subject), record.facts));
    memcpy(payload, &given, sizeof given);
    memcpy(payload + sizeof given, &record, sizeof record);
    CHECK_EQ_I64(test, wiring_fold(SETS_OK_GIVEN, payload, sizeof payload), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold(SETS_CLOCK_TICK, &tick, sizeof tick), EVTEST_OK);
}

static void t_the_module_is_wired_and_folds_every_kind(ctest_t *test) {
    calendar_drop_event drop = {{0}};
    CHECK_EQ_I64(test, wiring_open(), EVTEST_OK);
    wiring_fold_calendar(test);
    wiring_fold_rest(test);
    CHECK(test, wiring_state.book.nights[0].oks[0].held == 1 && wiring_state.book.tick_us == WIRING_TIME_US);
    CHECK_EQ_U64(test, wiring_state.book.unapplied, 0);
    nights_bench_id(1, drop.event_id);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop), EVTEST_OK);
    CHECK(test, wiring_state.book.nights[0].parts == 0);
    memcpy(&wiring_kept, &wiring_state, sizeof wiring_kept);
    CHECK_EQ_I64(test, evtest_kit_refold(&wiring_kit), EVTEST_OK);
    CHECK(test, memcmp(&wiring_kept, &wiring_state, sizeof wiring_kept) == 0);
}

CTEST_SUITE("nights_wiring", {"the_module_is_wired_and_folds_every_kind", t_the_module_is_wired_and_folds_every_kind})
