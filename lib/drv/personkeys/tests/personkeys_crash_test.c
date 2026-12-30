#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { STORY_TEXTS = 8 };

static const char ada_name[] = "Ada Example";

typedef personkeys_rc (*crash_act)(void);

typedef struct crash_case {
    crash_act act;
    uint64_t steps;
} crash_case;

static personkeys_kit_image old_files;
static personkeys_kit_image new_files;
static personkeys_kit_image found;
static personkeys_kit_text kept[STORY_TEXTS];
static size_t kept_count;

static personkeys_rc make_eight(void) { return personkeys_make(personkeys_kit_store(), personkeys_kit_person(8), PERSONKEYS_KIT_NOW); }

static personkeys_rc change_seven(void) { return personkeys_change(personkeys_kit_store(), personkeys_kit_person(7)); }

static personkeys_rc destroy_seven(void) { return personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW); }

static personkeys_rc destroy_unknown(void) { return personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(6), PERSONKEYS_KIT_NOW); }

static personkeys_rc digest_begin(void) { return personkeys_digest_begin(personkeys_kit_store(), 0); }

static personkeys_rc digest_end(void) { return personkeys_digest_end(personkeys_kit_store()); }

static const crash_case crash_cases[] = {{make_eight, 4},      {change_seven, 4}, {destroy_seven, 8},
                                         {destroy_unknown, 8}, {digest_begin, 4}, {digest_end, 8}};

static bool prepared(void) {
    personkeys *store = personkeys_kit_store();
    if (!personkeys_kit_fresh() || personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW) != PERSONKEYS_OK) return false;
    if (personkeys_make(store, personkeys_kit_person(9), PERSONKEYS_KIT_NOW) != PERSONKEYS_OK) return false;
    if (personkeys_digest_begin(store, 0) != PERSONKEYS_OK || personkeys_digest_end(store) != PERSONKEYS_OK) return false;
    return personkeys_destroy(store, personkeys_kit_person(9), PERSONKEYS_KIT_NOW) == PERSONKEYS_OK;
}

static bool prepared_for(crash_act act) {
    bool good = prepared();
    if (act == digest_end) good = personkeys_digest_begin(personkeys_kit_store(), 0) == PERSONKEYS_OK && good;
    return personkeys_kit_look(&old_files) && good;
}

static void clean_run(ctest_t *test, const crash_case *crash) {
    CHECK(test, prepared_for(crash->act));
    uint64_t steps = simfs_steps(personkeys_kit_disk());
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, simfs_steps(personkeys_kit_disk()) - steps, crash->steps);
    CHECK(test, personkeys_kit_look(&new_files) && !personkeys_kit_same(&old_files, &new_files));
}

static bool one_of_both(void) {
    return personkeys_kit_look(&found) &&
           (personkeys_kit_same(&found, &old_files) || personkeys_kit_same(&found, &new_files));
}

static bool each_is_whole(void) {
    bool book = memcmp(found.book, old_files.book, sizeof found.book) == 0 || memcmp(found.book, new_files.book, sizeof found.book) == 0;
    bool list = memcmp(found.list, old_files.list, sizeof found.list) == 0 || memcmp(found.list, new_files.list, sizeof found.list) == 0;
    return book && list;
}

static bool nine_stays_destroyed(void) {
    return personkeys_make(personkeys_kit_store(), personkeys_kit_person(9), PERSONKEYS_KIT_NOW) == PERSONKEYS_ERASED;
}

static void crash_at(ctest_t *test, const crash_case *crash, uint64_t step) {
    CHECK(test, prepared_for(crash->act));
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_DIE, step));
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_E_FILE);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, one_of_both() && nine_stays_destroyed());
    personkeys_rc again = crash->act();
    CHECK(test, again == PERSONKEYS_OK || again == PERSONKEYS_HELD);
}

static void t_every_step(ctest_t *test) {
    for (size_t index = 0; index < sizeof crash_cases / sizeof crash_cases[0]; index++) {
        clean_run(test, &crash_cases[index]);
        for (uint64_t step = 1; step <= crash_cases[index].steps; step++) crash_at(test, &crash_cases[index], step);
    }
}

static void t_after_the_list(ctest_t *test) {
    const crash_case crash = {destroy_seven, 8};
    clean_run(test, &crash);
    for (uint64_t step = 1; step <= crash.steps; step++) {
        CHECK(test, prepared_for(destroy_seven) && personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, destroy_seven(), PERSONKEYS_E_FILE);
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        CHECK(test, personkeys_kit_look(&found));
        CHECK(test, personkeys_kit_same(&found, step < 4u ? &old_files : &new_files));
        CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), step < 4u ? 1u : 2u);
    }
}

static personkeys_rc first_start(void) {
    personkeys_config config = personkeys_kit_config();
    config.may_begin = true;
    return personkeys_start(personkeys_kit_store(), &config);
}

static void t_first_start(ctest_t *test) {
    for (uint64_t step = 1; step <= 8u; step++) {
        CHECK(test, personkeys_kit_empty_disk() && personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, first_start(), PERSONKEYS_E_FILE);
        CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(1), PERSONKEYS_KIT_NOW), PERSONKEYS_E_SHUT);
        CHECK_EQ_I64(test, personkeys_kit_begin(), PERSONKEYS_OK);
        CHECK(test, personkeys_kit_look(&found));
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    }
}

static void check_failed(ctest_t *test, const crash_case *crash, simfs_fault_kind_t kind, uint64_t arg) {
    static personkeys_kit_text text;
    CHECK(test, prepared_for(crash->act) && personkeys_kit_fault(kind, arg));
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_E_FILE);
    CHECK(test, personkeys_kit_look(&found) && each_is_whole());
    CHECK(test, simfs_fault(personkeys_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, nine_stays_destroyed());
    if (crash->act == destroy_seven) {
        CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_ERASED);
    }
}

static void t_failed_writes(ctest_t *test) {
    for (size_t index = 0; index < sizeof crash_cases / sizeof crash_cases[0]; index++) {
        clean_run(test, &crash_cases[index]);
        for (uint64_t write = 1; write <= crash_cases[index].steps / 4u; write++) {
            check_failed(test, &crash_cases[index], SIMFS_FAULT_FSYNC_IO, 2u * write - 1u);
            check_failed(test, &crash_cases[index], SIMFS_FAULT_FSYNC_IO, 2u * write);
            check_failed(test, &crash_cases[index], SIMFS_FAULT_RENAME_IO, write);
        }
        check_failed(test, &crash_cases[index], SIMFS_FAULT_NO_SPACE, 1);
    }
}

static void t_failed_destroy(ctest_t *test) {
    static personkeys_kit_text text;
    personkeys *store = personkeys_kit_store();
    CHECK(test, prepared());
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    for (size_t turn = 0; turn < 2u; turn++) {
        CHECK_EQ_I64(test, destroy_seven(), PERSONKEYS_E_FILE);
        CHECK_EQ_I64(test, personkeys_kit_open(&text), PERSONKEYS_ERASED);
        CHECK_EQ_U64(test, personkeys_erasures(store), 1);
    }
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(test, destroy_seven(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 2);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&text), PERSONKEYS_ERASED);
}

static uint64_t version_of_seven(void) {
    static personkeys_kit_text text;
    personkeys_rc result = personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &text);
    return result == PERSONKEYS_OK && personkeys_kit_reads(&text, ada_name) ? text.label.key_version : 0u;
}

static void t_failed_change(ctest_t *test) {
    CHECK(test, prepared() && personkeys_kit_look(&old_files));
    CHECK_EQ_U64(test, version_of_seven(), 1);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    CHECK_EQ_I64(test, change_seven(), PERSONKEYS_E_FILE);
    CHECK_EQ_I64(test, change_seven(), PERSONKEYS_E_FILE);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_U64(test, version_of_seven(), 1);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &old_files));
    CHECK_EQ_I64(test, change_seven(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, version_of_seven(), 2);
}

static void keep(uint32_t person) {
    personkeys_kit_text *text = &kept[kept_count];
    if (personkeys_kit_seal(personkeys_kit_person(person), PERSONSEAL_NAME, ada_name, text) == PERSONKEYS_OK) kept_count++;
}

static void texts_go_out(void) {
    personkeys *store = personkeys_kit_store();
    kept_count = 0;
    (void)personkeys_make(store, personkeys_kit_person(1), PERSONKEYS_KIT_NOW);
    keep(1);
    (void)personkeys_change(store, personkeys_kit_person(1));
    keep(1);
    (void)personkeys_make(store, personkeys_kit_person(2), PERSONKEYS_KIT_NOW);
    keep(2);
    (void)personkeys_destroy(store, personkeys_kit_person(3), PERSONKEYS_KIT_NOW);
    keep(1);
    (void)personkeys_change(store, personkeys_kit_person(2));
    keep(2);
}

static void check_kept(ctest_t *test) {
    for (size_t index = 0; index < kept_count; index++) CHECK(test, personkeys_kit_reads(&kept[index], ada_name));
}

static size_t texts_before(uint64_t step) {
    static const uint8_t last_steps[] = {4, 8, 12, 20, 24};
    size_t count = 0;
    for (size_t index = 0; index < sizeof last_steps; index++) count += step > last_steps[index] ? 1u : 0u;
    return count;
}

static void t_synced_first(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    uint64_t steps = simfs_steps(personkeys_kit_disk());
    texts_go_out();
    steps = simfs_steps(personkeys_kit_disk()) - steps;
    CHECK(test, kept_count == 5u && steps == 24u);
    for (uint64_t step = 1; step <= steps; step++) {
        CHECK(test, personkeys_kit_fresh() && personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        texts_go_out();
        CHECK_EQ_U64(test, kept_count, texts_before(step));
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        check_kept(test);
        CHECK(test, personkeys_kit_fresh() && personkeys_kit_fault(SIMFS_FAULT_CRASH, step));
        texts_go_out();
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        check_kept(test);
    }
}

CTEST_SUITE("personkeys_crash", {"a_crash_at_every_file_step", t_every_step},
            {"a_destroyed_key_is_gone_from_the_sync_of_the_list_on", t_after_the_list},
            {"a_crash_at_every_step_of_the_first_start", t_first_start},
            {"after_a_failed_write_the_same_call_works", t_failed_writes},
            {"a_key_whose_destruction_failed_is_out_of_use_at_once", t_failed_destroy},
            {"a_failed_change_makes_no_version", t_failed_change},
            {"no_text_leaves_before_its_key_is_synced", t_synced_first})
