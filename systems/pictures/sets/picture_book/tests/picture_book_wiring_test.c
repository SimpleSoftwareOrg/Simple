#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

enum { WIRING_AREA = 65536, WIRING_JOURNAL = 65536, WIRING_TIME_US = 1000000 };

static _Alignas(8) unsigned char wiring_area[WIRING_AREA];
static _Alignas(8) unsigned char wiring_journal[WIRING_JOURNAL];
static picture_book_state wiring_state;
static picture_book_state wiring_kept;
static evtest_kit wiring_kit;

static const ev_instance wiring_instances[] = {
    {.module = &picture_book_module, .state = &wiring_state, .state_bytes = sizeof wiring_state},
};

static const ev_subsystem wiring_subsystem = {.name = "sets", .catalog = &sets_catalog, .instances = wiring_instances, .instance_count = 1};

static evtest_rc wiring_open(void) {
    static evtest_config config;
    config = (evtest_config){.system_name = "pictures", .subsystem = &wiring_subsystem, .foreign = &pictures_foreign,
                            .module = "sets.book", .area = wiring_area, .area_bytes = sizeof wiring_area, .system_number = 10};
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

static evtest_rc wiring_fold_ok(uint32_t number) {
    static unsigned char payload[SETS_OK_GIVEN_BYTES + SETS_OK_RECORD_BYTES];
    static sets_ok_record record;
    sets_ok_given given = {.number = number, .person = 7, .set_count = 1};
    record = picture_book_bench_record(1, 1);
    picture_book_bench_name(&record, 3, 5);
    memcpy(payload, &given, sizeof given);
    memcpy(payload + sizeof given, &record, sizeof record);
    return wiring_fold(SETS_OK_GIVEN, payload, sizeof payload);
}

static evtest_rc wiring_fold_note(void) {
    static unsigned char payload[SETS_NOTE_SET_BYTES + 4];
    sets_note_set note = {.person = 7, .text_bytes = 4, .subject_kind = 1};
    picture_book_bench_night(1, note.subject);
    memcpy(payload, &note, sizeof note);
    memcpy(payload + sizeof note, "bold", 4);
    return wiring_fold(SETS_NOTE_SET, payload, sizeof payload);
}

static void wiring_fold_own(ctest_t *test) {
    static sets_attached own;
    sets_ok_taken_back back = {.number = 1, .person = 7};
    sets_size_waived waived = {.person = 7, .subject_kind = 1, .size = 5, .waived = 1};
    own = picture_book_bench_own(1, 3, 5);
    picture_book_bench_night(1, waived.subject);
    CHECK_EQ_I64(test, wiring_fold(SETS_ATTACHED, &own, sizeof own), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold_ok(1), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold(SETS_OK_TAKEN_BACK, &back, sizeof back), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold_note(), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold(SETS_SIZE_WAIVED, &waived, sizeof waived), EVTEST_OK);
}

static void t_the_module_is_wired_and_folds_every_kind(ctest_t *test) {
    calendar_event_set event = {.start_utc = 1, .end_utc = 77, .brand = 1};
    picture_book_bench_night(1, event.event_id);
    CHECK_EQ_I64(test, wiring_open(), EVTEST_OK);
    wiring_fold_own(test);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event), EVTEST_OK);
    const picture_book_set *set = picture_book_find(&wiring_state.book, 1, event.event_id);
    CHECK(test, set != NULL && set->note == 1 && set->end_s == 77);
    CHECK_EQ_U64(test, wiring_state.book.actions[1].taken_back, 1);
    CHECK_EQ_U64(test, wiring_state.book.counts.malformed, 0);
    memcpy(&wiring_kept, &wiring_state, sizeof wiring_kept);
    CHECK_EQ_I64(test, evtest_kit_refold(&wiring_kit), EVTEST_OK);
    CHECK(test, memcmp(&wiring_kept, &wiring_state, sizeof wiring_kept) == 0);
}

static void t_the_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(picture_book_state), 663072);
    CHECK_EQ_U64(test, sizeof(picture_book_set), 2984);
    CHECK_EQ_U64(test, sizeof(picture_book_place), 368);
    CHECK_EQ_U64(test, PICTURE_BOOK_SETS, 192);
    CHECK_EQ_U64(test, PICTURE_BOOK_PLACES, 8);
    CHECK_EQ_U64(test, PICTURE_BOOK_NOTES, 64);
    CHECK_EQ_U64(test, PICTURE_BOOK_ENDS, 512);
    CHECK_EQ_U64(test, PICTURE_BOOK_ACTIONS, 32);
    CHECK_EQ_U64(test, PICTURE_BOOK_KEEP_DAYS, 90);
}

CTEST_SUITE("picture_book_wiring",
            {"the_module_is_wired_and_folds_every_kind", t_the_module_is_wired_and_folds_every_kind},
            {"the_sizes_are_pinned", t_the_sizes_are_pinned})
