#include "systems/screens/book/screens_people/tests/screens_people_bench.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

#include "systems/screens/book/catalog/screens_catalog.h"

enum { AREA_BYTES = 65536, JOURNAL_BYTES = 262144, PAYLOAD_BYTES = 512, TIME_US = 1000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static screens_people_state people_state;
static evtest_kit kit;
static _Alignas(8) unsigned char payload[PAYLOAD_BYTES];
static int64_t fold_time_us = TIME_US;

static const ev_instance shared[] = {
    {.module = &screens_people_module, .state = &people_state, .state_bytes = sizeof people_state},
};

static const ev_subsystem subsystem = {.name = "book", .catalog = &screens_catalog};

bool screens_people_bench_open(void) {
    evtest_config config = {.system_name = "screens", .subsystem = &subsystem, .foreign = &screens_foreign, .shared = shared,
                            .shared_count = 1, .module = "screens.people", .area = area, .area_bytes = sizeof area,
                            .system_number = 9};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal};
    memset(&kit, 0, sizeof kit);
    memset(&people_state, 0, sizeof people_state);
    fold_time_us = TIME_US;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

const screens_people_book *screens_people_bench_book(void) {
    return evtest_state(&kit.bench, "screens.people", NULL);
}

evtest_rc screens_people_bench_fold(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = fold_time_us, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

void screens_people_bench_at(int64_t time_us) {
    fold_time_us = time_us;
}

void screens_people_bench_source(uint64_t source_seq) {
    evtest_set_source(&kit.bench, source_seq);
}

static uint16_t length_of(const char *text) {
    return testfit_u16(strlen(text));
}

evtest_rc screens_people_bench_added(uint32_t person, const char *name, const char *email) {
    memset(payload, 0, sizeof payload);
    people_added added = {.person = person, .name_bytes = length_of(name), .email_bytes = length_of(email)};
    memcpy(payload, &added, sizeof added);
    memcpy(payload + sizeof added, name, added.name_bytes);
    memcpy(payload + sizeof added + added.name_bytes, email, added.email_bytes);
    return screens_people_bench_fold(SCREENS_FOREIGN_PEOPLE_ADDED, payload, testfit_u32(sizeof added + added.name_bytes + added.email_bytes));
}

evtest_rc screens_people_bench_named(uint32_t person, const char *name) {
    memset(payload, 0, sizeof payload);
    people_named named = {.person = person, .name_bytes = length_of(name)};
    memcpy(payload, &named, sizeof named);
    memcpy(payload + sizeof named, name, named.name_bytes);
    return screens_people_bench_fold(SCREENS_FOREIGN_PEOPLE_NAMED, payload, testfit_u32(sizeof named + named.name_bytes));
}

evtest_rc screens_people_bench_email(uint32_t person, const char *email) {
    memset(payload, 0, sizeof payload);
    people_email_set changed = {.person = person, .email_bytes = length_of(email)};
    memcpy(payload, &changed, sizeof changed);
    memcpy(payload + sizeof changed, email, changed.email_bytes);
    return screens_people_bench_fold(SCREENS_FOREIGN_PEOPLE_EMAIL_SET, payload, testfit_u32(sizeof changed + changed.email_bytes));
}

evtest_rc screens_people_bench_removed(uint32_t person) {
    people_removed removed = {.person = person};
    return screens_people_bench_fold(SCREENS_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed);
}

evtest_rc screens_people_bench_owners(uint8_t count, const char *const *emails) {
    memset(payload, 0, sizeof payload);
    people_owners_seeded seeded = {.count = count};
    uint8_t *lengths[SCREENS_PEOPLE_OWNERS] = {&seeded.email_1_bytes, &seeded.email_2_bytes, &seeded.email_3_bytes,
                                            &seeded.email_4_bytes};
    uint32_t used = sizeof seeded;
    for (uint8_t index = 0; index < count && index < SCREENS_PEOPLE_OWNERS; index++) {
        *lengths[index] = testfit_u8(strlen(emails[index]));
        memcpy(payload + used, emails[index], *lengths[index]);
        used += *lengths[index];
    }
    memcpy(payload, &seeded, sizeof seeded);
    return screens_people_bench_fold(SCREENS_FOREIGN_PEOPLE_OWNERS_SEEDED, payload, used);
}

bool screens_people_bench_owner(uint32_t person) {
    return screens_people_owns(screens_people_bench_book(), person);
}
