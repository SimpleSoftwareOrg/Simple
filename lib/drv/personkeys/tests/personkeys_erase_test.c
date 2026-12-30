#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { LINES = 6, PEOPLE = 40, KEYS_OF_ADA = 3 };

static const char ada_address[] = "ada@club.example";
static const char ada_name[] = "Ada Example";
static const char ben_name[] = "Ben Example";
static const char machine_name[] = "machine two";

static personkeys_kit_text lines[LINES];
static personkeys_kit_image before;
static personkeys_kit_image after;
static uint8_t ada_keys[KEYS_OF_ADA][PERSONSEAL_KEY_BYTES];

static void ada_and_ben(ctest_t *test) {
    personkeys_owner ada = personkeys_kit_person(7);
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), ada, PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(ada, PERSONSEAL_ADDRESS, ada_address, &lines[0]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), ada), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(ada, PERSONSEAL_NAME, ada_name, &lines[1]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), ada), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(ada, PERSONSEAL_ADDRESS, ada_address, &lines[2]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(8), PERSONSEAL_NAME, ben_name, &lines[3]), PERSONKEYS_OK);
}

static void keys_taken(ctest_t *test) {
    static const uint8_t none[PERSONSEAL_KEY_BYTES];
    const uint8_t *row = before.book + PERSONKEYS_KIT_FIRST_ROW + PERSONKEYS_KIT_ROW_BYTES;
    memcpy(ada_keys, row + PERSONKEYS_KIT_KEYS_PLACE, sizeof ada_keys);
    for (size_t index = 0; index < KEYS_OF_ADA; index++) CHECK(test, memcmp(ada_keys[index], none, sizeof none) != 0);
}

static bool found_anywhere(core_str_t words) {
    return personkeys_kit_holds(after.book, sizeof after.book, words) ||
           personkeys_kit_holds(after.list, sizeof after.list, words) ||
           personkeys_kit_holds(lines, sizeof lines, words) ||
           personkeys_kit_holds(personkeys_kit_store(), sizeof(personkeys), words);
}

static void check_nothing_left(ctest_t *test) {
    CHECK(test, personkeys_kit_look(&after));
    CHECK(test, !found_anywhere(core_str_from_cstr(ada_address)));
    CHECK(test, !found_anywhere(core_str_from_cstr(ada_name)));
    for (size_t index = 0; index < KEYS_OF_ADA; index++) {
        CHECK(test, !found_anywhere((core_str_t){(const char *)ada_keys[index], PERSONSEAL_KEY_BYTES}));
    }
    for (size_t index = 0; index < 3u; index++) {
        CHECK_EQ_I64(test, personkeys_kit_open(&lines[index]), PERSONKEYS_ERASED);
        CHECK_EQ_U64(test, personkeys_kit_opened().len, 0);
    }
    CHECK(test, personkeys_kit_reads(&lines[3], ben_name));
}

static void t_erased_is_unreadable(ctest_t *test) {
    ada_and_ben(test);
    CHECK(test, personkeys_kit_reads(&lines[0], ada_address) && personkeys_kit_reads(&lines[1], ada_name));
    CHECK(test, personkeys_kit_reads(&lines[2], ada_address) && personkeys_kit_look(&before));
    keys_taken(test);
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    check_nothing_left(test);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_nothing_left(test);
}

static void t_twice(ctest_t *test) {
    uint64_t steps;
    ada_and_ben(test);
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&before));
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 1);
    steps = simfs_steps(personkeys_kit_disk());
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_U64(test, simfs_steps(personkeys_kit_disk()), steps);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&after) && personkeys_kit_same(&before, &after));
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 1);
}

static void check_no_key(ctest_t *test, personkeys_owner owner) {
    personkeys *store = personkeys_kit_store();
    CHECK_EQ_I64(test, personkeys_make(store, owner, PERSONKEYS_KIT_NOW), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_change(store, owner), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_kit_seal(owner, PERSONSEAL_NAME, ada_name, &lines[4]), PERSONKEYS_ERASED);
    CHECK_EQ_U64(test, lines[4].length, 0);
}

static void t_no_new_key(ctest_t *test) {
    ada_and_ben(test);
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(9), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    check_no_key(test, personkeys_kit_person(7));
    check_no_key(test, personkeys_kit_person(9));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_no_key(test, personkeys_kit_person(7));
    check_no_key(test, personkeys_kit_person(9));
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 2);
}

static void two_fives(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_invitation(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_waiting(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(5), PERSONSEAL_NAME, ada_name, &lines[0]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_invitation(5), PERSONSEAL_NAME, ben_name, &lines[1]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(5), PERSONSEAL_NAME, ben_name, &lines[2]), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&before));
}

static void check_one_gone(ctest_t *test, size_t gone) {
    static const char *const names[] = {ada_name, ben_name, ben_name};
    for (size_t index = 0; index < 3u; index++) {
        if (index == gone) CHECK_EQ_I64(test, personkeys_kit_open(&lines[index]), PERSONKEYS_ERASED);
        if (index != gone) CHECK(test, personkeys_kit_reads(&lines[index], names[index]));
    }
}

static void t_two_fives(ctest_t *test) {
    const personkeys_owner owners[] = {personkeys_kit_person(5), personkeys_kit_invitation(5), personkeys_kit_waiting(5)};
    for (size_t gone = 0; gone < 3u; gone++) {
        two_fives(test);
        CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), owners[gone], PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
        check_one_gone(test, gone);
        CHECK(test, personkeys_kit_put_book(before.book, before.book_bytes));
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        check_one_gone(test, gone);
    }
}

static void t_installation(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_installation(), PERSONSEAL_KEYRING_NAME, machine_name, &lines[0]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(store, personkeys_kit_installation()), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_installation(), PERSONSEAL_KEYRING_NAME, machine_name, &lines[1]), PERSONKEYS_OK);
    for (uint32_t number = 1; number <= PEOPLE; number++) {
        CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(number), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(number), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    }
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_installation(), PERSONKEYS_KIT_NOW), PERSONKEYS_E_ARG);
    CHECK_EQ_U64(test, personkeys_erasures(store), PEOPLE);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), PEOPLE);
    CHECK_EQ_U64(test, lines[1].label.key_version, 2);
    CHECK(test, personkeys_kit_reads(&lines[0], machine_name) && personkeys_kit_reads(&lines[1], machine_name));
}

static void t_used_invitation(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    char name[PERSONSEAL_NAME_MOST] = {0};
    two_fives(test);
    CHECK_EQ_I64(test, personkeys_kit_open(&lines[1]), PERSONKEYS_OK);
    memcpy(name, personkeys_kit_opened().ptr, personkeys_kit_opened().len);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(6), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(6), PERSONSEAL_NAME, name, &lines[3]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_invitation(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_waiting(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&lines[1]), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_kit_open(&lines[2]), PERSONKEYS_ERASED);
    CHECK(test, personkeys_kit_reads(&lines[3], ben_name) && personkeys_kit_look(&after));
    for (size_t place = 2; place < 4u; place++) {
        const uint8_t *row = before.book + PERSONKEYS_KIT_FIRST_ROW + place * PERSONKEYS_KIT_ROW_BYTES;
        core_str_t key = {(const char *)row + PERSONKEYS_KIT_KEYS_PLACE, PERSONSEAL_KEY_BYTES};
        CHECK(test, personkeys_kit_holds(before.book, sizeof before.book, key) && !found_anywhere(key));
    }
}

static void t_failed_make(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&before));
    const uint8_t *row = before.book + PERSONKEYS_KIT_FIRST_ROW + PERSONKEYS_KIT_ROW_BYTES;
    core_str_t key = {(const char *)row + PERSONKEYS_KIT_KEYS_PLACE, PERSONSEAL_KEY_BYTES};
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(5), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NONE, 0));
    CHECK(test, personkeys_kit_holds(store, sizeof *store, key));
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, !personkeys_kit_holds(store, sizeof *store, key));
}

CTEST_SUITE("personkeys_erase", {"an_erased_person_cannot_be_read_from_list_and_store", t_erased_is_unreadable},
            {"erasing_twice_changes_nothing", t_twice}, {"an_erased_number_gets_no_new_key", t_no_new_key},
            {"person_five_and_invitation_five_are_two", t_two_fives},
            {"the_key_of_the_installation_stays", t_installation},
            {"a_used_invitation_leaves_no_key", t_used_invitation},
            {"a_failed_make_leaves_no_second_copy_of_a_key", t_failed_make})
