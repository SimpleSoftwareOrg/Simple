#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

static const char ada_name[] = "Ada Example";
static const char ben_name[] = "Ben Example";

static personkeys_kit_image copy;
static personkeys_kit_image later;
static personkeys_kit_image found;
static personkeys_kit_text ada;
static personkeys_kit_text ben;

static void copied_then_erased(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &ada), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(8), PERSONSEAL_NAME, ben_name, &ben), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&copy));
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(9), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(9), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&later) && personkeys_kit_put_book(copy.book, copy.book_bytes));
}

static core_str_t key_of_ada(void) {
    const uint8_t *row = copy.book + PERSONKEYS_KIT_FIRST_ROW + PERSONKEYS_KIT_ROW_BYTES;
    return (core_str_t){(const char *)row + PERSONKEYS_KIT_KEYS_PLACE, PERSONSEAL_KEY_BYTES};
}

static void t_with_the_list(ctest_t *test) {
    copied_then_erased(test);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_holds(found.book, sizeof found.book, key_of_ada()));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && !personkeys_kit_holds(found.book, sizeof found.book, key_of_ada()));
    CHECK(test, personkeys_kit_same(&found, &later));
    CHECK_EQ_I64(test, personkeys_kit_open(&ada), PERSONKEYS_ERASED);
    CHECK(test, personkeys_kit_reads(&ben, ben_name));
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(9), PERSONKEYS_KIT_NOW), PERSONKEYS_ERASED);
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 2);
}

static void check_does_not_open(ctest_t *test, personkeys_rc expected) {
    CHECK_EQ_I64(test, personkeys_kit_restart(), expected);
    CHECK_EQ_I64(test, personkeys_kit_open(&ada), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_kit_open(&ben), PERSONKEYS_E_SHUT);
    CHECK(test, !personkeys_kit_holds(personkeys_kit_store(), sizeof(personkeys), key_of_ada()));
}

static personkeys_rc make_another(void) { return personkeys_make(personkeys_kit_store(), personkeys_kit_person(11), PERSONKEYS_KIT_NOW); }

static personkeys_rc change_another(void) { return personkeys_change(personkeys_kit_store(), personkeys_kit_person(8)); }

static personkeys_rc begin_digest(void) { return personkeys_digest_begin(personkeys_kit_store(), 0); }

static void copied_then_not_written(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &ada), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&copy) && personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NONE, 0));
}

static void t_listed_before_other_writes(ctest_t *test) {
    personkeys_rc (*const writes[])(void) = {make_another, change_another, begin_digest};
    for (size_t index = 0; index < sizeof writes / sizeof writes[0]; index++) {
        copied_then_not_written(test);
        CHECK_EQ_I64(test, writes[index](), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
        CHECK(test, personkeys_kit_put_book(copy.book, copy.book_bytes));
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_kit_open(&ada), PERSONKEYS_ERASED);
    }
}

static void t_without_the_list(ctest_t *test) {
    copied_then_erased(test);
    CHECK(test, personkeys_kit_remove("people.gone"));
    check_does_not_open(test, PERSONKEYS_E_LIST);
    CHECK_EQ_I64(test, personkeys_kit_begin(), PERSONKEYS_E_LIST);
    CHECK(test, personkeys_kit_put_list(later.list, later.list_bytes - 1u));
    check_does_not_open(test, PERSONKEYS_E_LIST);
    CHECK(test, personkeys_kit_put_list(later.list, later.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&ada), PERSONKEYS_ERASED);
}

static void t_nothing_opens_first(ctest_t *test) {
    for (uint64_t step = 1; step <= 8u; step++) {
        copied_then_erased(test);
        CHECK(test, personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        personkeys_config config = personkeys_kit_config();
        CHECK_EQ_I64(test, personkeys_start(personkeys_kit_store(), &config), PERSONKEYS_E_FILE);
        CHECK_EQ_I64(test, personkeys_kit_open(&ben), PERSONKEYS_E_SHUT);
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_kit_open(&ada), PERSONKEYS_ERASED);
        CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &later));
    }
}

static void t_older_list(ctest_t *test) {
    copied_then_erased(test);
    CHECK(test, personkeys_kit_put_book(later.book, later.book_bytes));
    CHECK(test, personkeys_kit_put_list(copy.list, copy.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &later));
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 2);
}

static void t_a_lost_store(ctest_t *test) {
    copied_then_erased(test);
    CHECK(test, personkeys_kit_remove("people.keys"));
    check_does_not_open(test, PERSONKEYS_E_ABSENT);
    CHECK(test, !personkeys_kit_look(&found) && found.book_bytes == 0u);
    CHECK_EQ_I64(test, personkeys_kit_begin(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&ada), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_kit_open(&ben), PERSONKEYS_WRONG_KEY);
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 2);
}

static void t_a_good_start_reads_only(ctest_t *test) {
    copied_then_erased(test);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    uint64_t steps = simfs_steps(personkeys_kit_disk());
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    personkeys_config config = personkeys_kit_config();
    CHECK_EQ_I64(test, personkeys_start(personkeys_kit_store(), &config), PERSONKEYS_OK);
    CHECK_EQ_U64(test, simfs_steps(personkeys_kit_disk()), steps);
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 2);
    CHECK(test, personkeys_kit_reads(&ben, ben_name));
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(8), PERSONSEAL_NAME, ben_name, &ada), PERSONKEYS_E_FILE);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
}

static void refuse_config(ctest_t *test, const personkeys_config *config) {
    CHECK_EQ_I64(test, personkeys_start(personkeys_kit_store(), config), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(1), PERSONKEYS_KIT_NOW), PERSONKEYS_E_SHUT);
}

static void t_wrong_configuration(ctest_t *test) {
    static const ports_kfs_ops_t no_ops;
    static const ports_random_ops_t no_random;
    CHECK(test, personkeys_kit_fresh());
    const personkeys_config good = personkeys_kit_config();
    personkeys_config config = good;
    config.list_file = config.file;
    refuse_config(test, &config);
    config = good;
    config.file.len = 0;
    refuse_config(test, &config);
    config = good;
    config.list_file.ptr = NULL;
    refuse_config(test, &config);
    config = good;
    config.dir.ops = NULL;
    refuse_config(test, &config);
    config.dir.ops = &no_ops;
    refuse_config(test, &config);
    config = good;
    config.random.ops = NULL;
    refuse_config(test, &config);
    config.random.ops = &no_random;
    refuse_config(test, &config);
    refuse_config(test, NULL);
    CHECK_EQ_I64(test, personkeys_start(NULL, &good), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_start(personkeys_kit_store(), &good), PERSONKEYS_OK);
}

CTEST_SUITE("personkeys_copy", {"an_old_copy_brings_nobody_back", t_with_the_list},
            {"a_failed_destruction_is_listed_before_any_other_write", t_listed_before_other_writes},
            {"without_the_list_the_store_does_not_open", t_without_the_list},
            {"nothing_opens_before_the_keys_are_destroyed_again", t_nothing_opens_first},
            {"an_older_list_is_made_whole_again", t_older_list},
            {"a_lost_store_is_not_made_anew_in_silence", t_a_lost_store},
            {"a_start_that_changes_nothing_needs_no_room_on_the_disk", t_a_good_start_reads_only},
            {"a_wrong_configuration_is_refused", t_wrong_configuration})
