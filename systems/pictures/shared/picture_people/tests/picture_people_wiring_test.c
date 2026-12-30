#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/pictures/shared/picture_people/tests/picture_people_bench.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

enum { WIRING_AREA = 65536, WIRING_JOURNAL = 65536, WIRING_TIME_US = 1000 };

static _Alignas(8) unsigned char wiring_area[WIRING_AREA];
static _Alignas(8) unsigned char wiring_journal[WIRING_JOURNAL];
static _Alignas(8) unsigned char wiring_payload[256];
static picture_people_state wiring_state;
static picture_people_state wiring_kept;
static evtest_kit wiring_kit;

static const ev_instance wiring_shared[] = {
    {.module = &picture_people_module, .state = &wiring_state, .state_bytes = sizeof wiring_state},
};

static const ev_subsystem wiring_subsystem = {.name = "sets", .catalog = &sets_catalog};

static evtest_rc wiring_open(void) {
    static evtest_config config;
    config = (evtest_config){.system_name = "pictures", .subsystem = &wiring_subsystem, .foreign = &pictures_foreign,
                             .shared = wiring_shared, .shared_count = 1, .module = "pictures.people", .area = wiring_area,
                             .area_bytes = sizeof wiring_area, .system_number = 10};
    static evtest_kit_config extra;
    extra = (evtest_kit_config){.journal = wiring_journal, .journal_bytes = sizeof wiring_journal};
    memset(&wiring_kit, 0, sizeof wiring_kit);
    memset(&wiring_state, 0, sizeof wiring_state);
    return evtest_kit_open(&wiring_kit, &config, &extra, NULL);
}

static evtest_rc wiring_fold(uint16_t kind, const void *payload, uint32_t length) {
    static _Alignas(8) unsigned char kept[256];
    static evtest_event event;
    if (length > sizeof kept) return EVTEST_ARG;
    if (payload != NULL && length > 0u) memcpy(kept, payload, length);
    event = (evtest_event){.kind = kind, .len = length, .payload = payload != NULL ? kept : NULL, .time_us = WIRING_TIME_US, .stored = true};
    return evtest_kit_fold(&wiring_kit, &event);
}

static void wiring_fold_people(ctest_t *test) {
    people_added added = {.person = 1, .name_bytes = 3, .email_bytes = 10};
    people_email_set email = {.person = 1, .email_bytes = 9};
    memcpy(wiring_payload, &added, sizeof added);
    memcpy(wiring_payload + sizeof added, "Adaada@x.test", 13);
    uint32_t fixed = sizeof added;
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_PEOPLE_ADDED, wiring_payload, fixed + 13), EVTEST_OK);
    memcpy(wiring_payload, &email, sizeof email);
    memcpy(wiring_payload + sizeof email, "bo@x.test", 9);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_PEOPLE_EMAIL_SET, wiring_payload, fixed + 9), EVTEST_OK);
}

static void wiring_fold_rights(ctest_t *test) {
    editorial_posting_editor_set editor = {.person = 1, .role = 2};
    editorial_posting_approver_set approver = {.person = 1, .enabled = 1};
    people_removed removed = {.person = 2};
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver), EVTEST_OK);
    CHECK_EQ_I64(test, wiring_fold(PICTURES_FOREIGN_PEOPLE_REMOVED, &removed, sizeof removed), EVTEST_OK);
}

static void t_the_module_is_wired_and_folds_every_kind(ctest_t *test) {
    uint32_t person = 0;
    CHECK_EQ_I64(test, wiring_open(), EVTEST_OK);
    wiring_fold_people(test);
    wiring_fold_rights(test);
    core_str_t email = {.ptr = "bo@x.test", .len = 9};
    CHECK_EQ_U64(test, picture_people_right(&wiring_state.book, email, &person), 3);
    memcpy(&wiring_kept, &wiring_state, sizeof wiring_kept);
    CHECK_EQ_I64(test, evtest_kit_refold(&wiring_kit), EVTEST_OK);
    CHECK(test, memcmp(&wiring_kept, &wiring_state, sizeof wiring_kept) == 0);
}

CTEST_SUITE("picture_people_wiring", {"the_module_is_wired_and_folds_every_kind", t_the_module_is_wired_and_folds_every_kind})
