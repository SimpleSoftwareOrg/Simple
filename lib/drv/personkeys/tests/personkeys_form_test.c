#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum {
    FORM_PLACE = 39,
    COUNT_PLACE = 43,
    LAST_LOW = PERSONKEYS_KIT_LAST_PLACE + 3,
    DAY_PLACE = 6,
    LIVES_PLACE = 5,
    ROW = PERSONKEYS_KIT_ROW_BYTES,
    GONE_ROW = sizeof(personkeys_gone),
    LIST_FIRST = PERSONKEYS_KIT_HEAD_BYTES,
    BOOK_FIRST = PERSONKEYS_KIT_FIRST_ROW,
    PERSON_ROW = BOOK_FIRST + ROW,
    GONE_PERSON_ROW = PERSON_ROW + ROW,
    LIVE_ROW = GONE_PERSON_ROW + ROW,
    GONE_WAITING_ROW = LIVE_ROW + ROW,
    LIST_LIVE = LIST_FIRST + GONE_ROW,
    LIST_GONE = LIST_LIVE + GONE_ROW
};

typedef struct form_damage {
    size_t place;
    uint8_t value;
    bool in_list;
} form_damage;

static const uint64_t today = PERSONKEYS_KIT_NOW;
static const uint64_t limit = PERSONKEYS_KIT_NOW + (uint64_t)PERSONKEYS_KEPT_DAYS * PERSONKEYS_KIT_DAY;
static const char ada_name[] = "Ada Example";

static personkeys_kit_image image;
static personkeys_kit_image old_files;
static personkeys_kit_image found;
static personkeys_kit_text person_text;
static personkeys_kit_text live_text;
static personkeys_kit_text gone_text;

static void people(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &person_text), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(9), today), PERSONKEYS_OK);
}

static void people_and_waiting(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    people(test);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(3), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(5), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(3), PERSONSEAL_NAME, ada_name, &live_text), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(5), PERSONSEAL_NAME, ada_name, &gone_text), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_waiting(5), today), PERSONKEYS_OK);
}

static void old_book(void) {
    old_files.book[FORM_PLACE] = '1';
    old_files.book[LAST_LOW] = 0;
    for (size_t place = BOOK_FIRST; place < old_files.book_bytes; place += ROW) memset(old_files.book + place + DAY_PLACE, 0, 2);
    personkeys_kit_sum(old_files.book, old_files.book_bytes);
}

static void old_list(void) {
    size_t end = LIST_FIRST;
    for (size_t place = LIST_FIRST; place < image.list_bytes; place += GONE_ROW) {
        if (image.list[place + LIVES_PLACE] > 0u) continue;
        memcpy(old_files.list + end, image.list + place, LIVES_PLACE);
        memset(old_files.list + end + LIVES_PLACE, 0, GONE_ROW - LIVES_PLACE);
        end += GONE_ROW;
    }
    memset(old_files.list + end, 0, sizeof old_files.list - end);
    old_files.list[FORM_PLACE] = '1';
    old_files.list[LAST_LOW] = 0;
    old_files.list[COUNT_PLACE] = ((end - LIST_FIRST) / GONE_ROW) & UINT8_MAX;
    old_files.list_bytes = end;
    personkeys_kit_sum(old_files.list, end);
}

static void as_old_files(ctest_t *test) {
    CHECK(test, personkeys_kit_look(&image));
    old_files = image;
    old_book();
    old_list();
    CHECK(test, personkeys_kit_put_book(old_files.book, old_files.book_bytes));
    CHECK(test, personkeys_kit_put_list(old_files.list, old_files.list_bytes));
}

static void check_people(ctest_t *test) {
    CHECK(test, personkeys_kit_reads(&person_text, ada_name));
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(9), today), PERSONKEYS_ERASED);
}

static void t_old_people(ctest_t *test) {
    people(test);
    as_old_files(test);
    uint64_t steps = simfs_steps(personkeys_kit_disk());
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_people(test);
    CHECK_EQ_U64(test, simfs_steps(personkeys_kit_disk()), steps);
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 1);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), today), PERSONKEYS_HELD);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &image));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_people(test);
}

static void check_waiting(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    check_people(test);
    CHECK(test, personkeys_kit_reads(&live_text, ada_name));
    CHECK_EQ_I64(test, personkeys_kit_open(&gone_text), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(4), today), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(5), today), PERSONKEYS_ERASED);
}

static void t_old_waiting(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    people_and_waiting(test);
    as_old_files(test);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_waiting(test);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), today), PERSONKEYS_HELD);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &image));
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(1), limit - 1u), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && found.list_bytes == image.list_bytes);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(2), limit), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && found.list_bytes == image.list_bytes - GONE_ROW);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_waiting(test);
}

static void t_old_beside_new(ctest_t *test) {
    people_and_waiting(test);
    as_old_files(test);
    CHECK(test, personkeys_kit_put_list(image.list, image.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_waiting(test);
    CHECK(test, personkeys_kit_put_book(image.book, image.book_bytes));
    CHECK(test, personkeys_kit_put_list(old_files.list, old_files.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &image));
    check_waiting(test);
}

static void t_crash_of_the_change(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    for (uint64_t step = 1; step <= 8u; step++) {
        people(test);
        as_old_files(test);
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        CHECK(test, personkeys_kit_fault(SIMFS_FAULT_DIE, step));
        CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(1), today), PERSONKEYS_E_FILE);
        CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
        check_people(test);
        CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(2), today), PERSONKEYS_OK);
    }
}

static void check_damage(ctest_t *test, const personkeys_kit_image *good, const form_damage *damage) {
    static personkeys_kit_image bad;
    bad = *good;
    uint8_t *file = damage->in_list ? bad.list : bad.book;
    file[damage->place] = damage->value;
    personkeys_kit_sum(file, damage->in_list ? bad.list_bytes : bad.book_bytes);
    CHECK(test, personkeys_kit_put_book(bad.book, bad.book_bytes) && personkeys_kit_put_list(bad.list, bad.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), damage->in_list ? PERSONKEYS_E_LIST : PERSONKEYS_E_STORE);
}

static void t_impossible_new(ctest_t *test) {
    static const form_damage damages[] = {
        {FORM_PLACE, '3', false},
        {LAST_LOW, 4, false},
        {PERSON_ROW + DAY_PLACE, 1, false},
        {GONE_PERSON_ROW + DAY_PLACE + 1, 1, false},
        {LIVE_ROW + DAY_PLACE + 1, 1, false},
        {FORM_PLACE, '3', true},
        {LAST_LOW, 4, true},
        {LIST_FIRST + LIVES_PLACE, 1, true},
        {LIST_FIRST + DAY_PLACE, 1, true},
        {LIST_LIVE + LIVES_PLACE, 2, true},
        {LIST_LIVE + DAY_PLACE, 1, true},
        {LIST_GONE + LIVES_PLACE, 1, true},
    };
    people_and_waiting(test);
    CHECK(test, personkeys_kit_look(&image));
    for (size_t index = 0; index < sizeof damages / sizeof damages[0]; index++) check_damage(test, &image, &damages[index]);
    CHECK(test, personkeys_kit_put_book(image.book, image.book_bytes) && personkeys_kit_put_list(image.list, image.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_waiting(test);
}

static void t_impossible_old(ctest_t *test) {
    static const form_damage damages[] = {
        {LAST_LOW, 5, false},
        {PERSON_ROW + DAY_PLACE, 1, false},
        {GONE_WAITING_ROW + DAY_PLACE, 1, false},
        {LAST_LOW, 5, true},
        {LIST_LIVE + LIVES_PLACE, 1, true},
        {LIST_LIVE + DAY_PLACE, 1, true},
    };
    people_and_waiting(test);
    as_old_files(test);
    for (size_t index = 0; index < sizeof damages / sizeof damages[0]; index++) check_damage(test, &old_files, &damages[index]);
}

CTEST_SUITE("personkeys_form", {"files_of_the_old_form_open_and_become_new", t_old_people},
            {"old_waiting_keys_get_their_day_at_the_first_write", t_old_waiting},
            {"one_old_file_beside_a_new_one_opens", t_old_beside_new},
            {"a_crash_while_the_form_changes_loses_nothing", t_crash_of_the_change},
            {"an_impossible_file_of_the_new_form_is_refused", t_impossible_new},
            {"an_impossible_file_of_the_old_form_is_refused", t_impossible_old})
