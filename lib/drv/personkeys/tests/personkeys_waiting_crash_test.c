#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { LOWEST_ALLOWED = 7, COPIED_NUMBER = 3, STEPS_PER_FILE = 4 };

static const uint64_t today = PERSONKEYS_KIT_NOW;
static const uint64_t limit = PERSONKEYS_KIT_NOW + (uint64_t)PERSONKEYS_KEPT_DAYS * PERSONKEYS_KIT_DAY;
static const char ada_name[] = "Ada Example";
static const char ada_address[] = "ada@club.example";

typedef personkeys_rc (*crash_act)(void);

typedef struct crash_case {
    crash_act act;
    uint64_t steps;
} crash_case;

static personkeys_kit_image copy;
static personkeys_kit_image found;
static personkeys_kit_text erased_text;
static personkeys_kit_text kept_text;

static personkeys_rc make_waiting(uint32_t number, uint64_t now) {
    return personkeys_make(personkeys_kit_store(), personkeys_kit_waiting(number), now);
}

static personkeys_rc forget_and_make(void) { return make_waiting(4, limit); }

static personkeys_rc forget_and_destroy(void) {
    return personkeys_destroy(personkeys_kit_store(), personkeys_kit_waiting(3), limit);
}

static personkeys_rc forget_and_make_person(void) {
    return personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), limit);
}

static const crash_case crash_cases[] = {{forget_and_make, 8}, {forget_and_destroy, 8}, {forget_and_make_person, 12}};

static bool prepared(void) {
    personkeys *store = personkeys_kit_store();
    if (!personkeys_kit_fresh()) return false;
    for (uint32_t number = 1; number <= 3u; number++) {
        if (make_waiting(number, today) != PERSONKEYS_OK) return false;
    }
    if (personkeys_kit_seal(personkeys_kit_waiting(1), PERSONSEAL_NAME, ada_name, &erased_text) != PERSONKEYS_OK) return false;
    if (personkeys_kit_seal(personkeys_kit_waiting(2), PERSONSEAL_NAME, ada_name, &kept_text) != PERSONKEYS_OK) return false;
    return personkeys_kit_look(&copy) && personkeys_destroy(store, personkeys_kit_waiting(1), today) == PERSONKEYS_OK;
}

static void check_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, personkeys_kit_open(&erased_text), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, make_waiting(1, limit), PERSONKEYS_ERASED);
    CHECK(test, personkeys_kit_reads(&kept_text, ada_name));
}

static void check_not_twice(ctest_t *test, crash_act act) {
    personkeys_rc again = act();
    CHECK(test, again == PERSONKEYS_OK || again == PERSONKEYS_HELD || again == PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, make_waiting(5, limit), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_put_book(copy.book, copy.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_numbers(test);
    CHECK_EQ_I64(test, make_waiting(4, limit), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, make_waiting(5, limit), PERSONKEYS_ERASED);
}

static void check_steps(ctest_t *test, const crash_case *crash) {
    CHECK(test, prepared());
    uint64_t steps = simfs_steps(personkeys_kit_disk());
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, simfs_steps(personkeys_kit_disk()) - steps, crash->steps);
}

static void t_every_step(ctest_t *test) {
    for (size_t index = 0; index < sizeof crash_cases / sizeof crash_cases[0]; index++) {
        check_steps(test, &crash_cases[index]);
        for (uint64_t step = 1; step <= crash_cases[index].steps; step++) {
            CHECK(test, prepared() && personkeys_kit_fault(SIMFS_FAULT_DIE, step));
            CHECK_EQ_I64(test, crash_cases[index].act(), PERSONKEYS_E_FILE);
            CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
            check_numbers(test);
            check_not_twice(test, crash_cases[index].act);
        }
    }
}

static void check_failed(ctest_t *test, const crash_case *crash, simfs_fault_kind_t kind, uint64_t arg) {
    CHECK(test, prepared() && personkeys_kit_fault(kind, arg));
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_E_FILE);
    check_numbers(test);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(test, crash->act(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_numbers(test);
}

static void t_failed_writes(ctest_t *test) {
    for (size_t index = 0; index < sizeof crash_cases / sizeof crash_cases[0]; index++) {
        for (uint64_t write = 1; write <= crash_cases[index].steps / STEPS_PER_FILE; write++) {
            check_failed(test, &crash_cases[index], SIMFS_FAULT_FSYNC_IO, 2u * write - 1u);
            check_failed(test, &crash_cases[index], SIMFS_FAULT_FSYNC_IO, 2u * write);
            check_failed(test, &crash_cases[index], SIMFS_FAULT_RENAME_IO, write);
        }
        check_failed(test, &crash_cases[index], SIMFS_FAULT_NO_SPACE, 1);
    }
}

static personkeys_mark newest_mark(void) {
    personkeys_marks marks;
    (void)personkeys_digests(personkeys_kit_store(), core_str_from_cstr(ada_address), &marks);
    return marks.mark[0];
}

static bool digest_copy_back(void) {
    personkeys *store = personkeys_kit_store();
    bool good = personkeys_kit_fresh();
    for (uint32_t number = 2; number <= COPIED_NUMBER; number++) {
        good = personkeys_digest_begin(store, 0) == PERSONKEYS_OK && personkeys_digest_end(store) == PERSONKEYS_OK && good;
    }
    return newest_mark().number == COPIED_NUMBER && good;
}

static void t_new_digest_key(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    for (uint64_t step = 1; step <= STEPS_PER_FILE; step++) {
        CHECK(test, digest_copy_back() && personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, personkeys_digest_begin(store, LOWEST_ALLOWED), PERSONKEYS_E_FILE);
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        personkeys_mark before = newest_mark();
        CHECK(test, before.number == COPIED_NUMBER || before.number == LOWEST_ALLOWED);
        personkeys_rc again = personkeys_digest_begin(store, LOWEST_ALLOWED);
        CHECK_EQ_I64(test, again, before.number == LOWEST_ALLOWED ? PERSONKEYS_HELD : PERSONKEYS_OK);
        personkeys_mark after = newest_mark();
        CHECK_EQ_U64(test, after.number, LOWEST_ALLOWED);
        CHECK(test, before.number != after.number || memcmp(before.digest, after.digest, sizeof after.digest) == 0);
        CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_digest_begin(store, LOWEST_ALLOWED), PERSONKEYS_OK);
        CHECK_EQ_U64(test, newest_mark().number, LOWEST_ALLOWED + 1);
    }
}

static void t_list_first(ctest_t *test) {
    for (uint64_t step = 1; step <= 2u * STEPS_PER_FILE; step++) {
        CHECK(test, prepared() && personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, forget_and_make(), PERSONKEYS_E_FILE);
        (void)simfs_revive(personkeys_kit_disk());
        CHECK(test, personkeys_kit_look(&found));
        CHECK(test, found.list[PERSONKEYS_KIT_LAST_PLACE + 3] >= found.book[PERSONKEYS_KIT_LAST_PLACE + 3]);
    }
}

CTEST_SUITE("personkeys_waiting_crash", {"a_crash_at_every_step_of_forgetting", t_every_step},
            {"a_failed_write_of_forgetting_can_be_repeated", t_failed_writes},
            {"a_crash_at_every_step_of_the_new_digest_key", t_new_digest_key},
            {"the_list_knows_a_number_before_the_store", t_list_first})
