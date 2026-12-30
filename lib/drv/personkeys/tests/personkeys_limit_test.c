#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { BYTE_BITS = 8, COUNT_PLACE = 40, STEP = 10, LAST_NUMBER = PERSONKEYS_NUMBERS * STEP };

static const char ada_name[] = "Ada Example";

static uint8_t book[PERSONKEYS_KIT_BOOK_BYTES + PERSONKEYS_KIT_ROW_BYTES];
static uint8_t list[PERSONKEYS_KIT_LIST_BYTES + sizeof(personkeys_gone)];

static void number_put(uint8_t *bytes, uint32_t number) {
    uint32_t rest = number;
    for (size_t place = sizeof number; place > 0; place--) {
        bytes[place - 1u] = rest & UINT8_MAX;
        rest >>= BYTE_BITS;
    }
}

static size_t rows_add(size_t row, uint8_t sort, size_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        uint8_t *place = book + PERSONKEYS_KIT_FIRST_ROW + row * PERSONKEYS_KIT_ROW_BYTES;
        place[0] = sort;
        number_put(place + 1, number * STEP);
        place[PERSONKEYS_ID_BYTES] = 1;
        memset(place + PERSONKEYS_KIT_KEYS_PLACE, 'k', PERSONSEAL_KEY_BYTES);
        row++;
    }
    return row;
}

static bool book_put(size_t rows) {
    size_t length = PERSONKEYS_KIT_FIRST_ROW + rows * PERSONKEYS_KIT_ROW_BYTES;
    number_put(book + COUNT_PLACE, rows & UINT32_MAX);
    personkeys_kit_sum(book, length);
    return personkeys_kit_put_book(book, length);
}

static bool made_with(size_t people, size_t invitations, size_t waiting) {
    static personkeys_kit_image image;
    if (!personkeys_kit_fresh() || !personkeys_kit_look(&image)) return false;
    memset(book, 0, sizeof book);
    memcpy(book, image.book, image.book_bytes);
    size_t rows = rows_add(1, PERSONSEAL_OF_PERSON, people);
    rows = rows_add(rows, PERSONSEAL_OF_INVITATION, invitations);
    number_put(book + PERSONKEYS_KIT_LAST_PLACE, (waiting * STEP) & UINT32_MAX);
    return book_put(rows_add(rows, PERSONSEAL_OF_WAITING, waiting));
}

static void check_full(ctest_t *test, personkeys_owner owner) {
    personkeys *store = personkeys_kit_store();
    CHECK_EQ_I64(test, personkeys_make(store, owner, PERSONKEYS_KIT_NOW), PERSONKEYS_E_FULL);
    CHECK_EQ_I64(test, personkeys_destroy(store, owner, PERSONKEYS_KIT_NOW), PERSONKEYS_E_FULL);
    CHECK_EQ_I64(test, personkeys_change(store, owner), PERSONKEYS_WRONG_KEY);
}

static void t_the_last_number(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, made_with(PERSONKEYS_NUMBERS - 1, 3, PERSONKEYS_NUMBERS));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    check_full(test, personkeys_kit_person(6));
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_invitation(6), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    check_full(test, personkeys_kit_waiting(UINT32_MAX));
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(5), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    check_full(test, personkeys_kit_person(6));
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(STEP), PERSONKEYS_KIT_NOW), PERSONKEYS_HELD);
}

static void t_a_full_store(ctest_t *test) {
    static personkeys_kit_text first;
    static personkeys_kit_text last;
    personkeys *store = personkeys_kit_store();
    CHECK(test, made_with(PERSONKEYS_NUMBERS, PERSONKEYS_NUMBERS, PERSONKEYS_NUMBERS));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(STEP), PERSONSEAL_NAME, ada_name, &first), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(LAST_NUMBER), PERSONSEAL_NAME, ada_name, &last), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(store, personkeys_kit_waiting(LAST_NUMBER)), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(STEP), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    check_full(test, personkeys_kit_person(1));
    check_full(test, personkeys_kit_invitation(1));
    check_full(test, personkeys_kit_waiting(LAST_NUMBER + 1));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&first), PERSONKEYS_ERASED);
    CHECK(test, personkeys_kit_reads(&last, ada_name));
}

static void t_too_many(ctest_t *test) {
    CHECK(test, made_with(PERSONKEYS_NUMBERS + 1, 0, 0));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_E_STORE);
    CHECK(test, made_with(0, PERSONKEYS_NUMBERS + 1, 0));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_E_STORE);
    CHECK(test, made_with(0, 0, PERSONKEYS_NUMBERS + 1));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_E_STORE);
    CHECK(test, made_with(PERSONKEYS_NUMBERS, PERSONKEYS_NUMBERS, PERSONKEYS_NUMBERS + 1));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_E_STORE);
}

static size_t list_all(void) {
    static const char words[] = "peopleg2";
    size_t count = 0;
    memset(list, 0, sizeof list);
    memcpy(list + PERSONSEAL_KEY_BYTES, words, PERSONKEYS_WORDS_BYTES);
    for (uint8_t sort = 1; sort <= PERSONKEYS_SORTS; sort++) {
        for (uint32_t number = 1; number <= PERSONKEYS_NUMBERS; number++) {
            uint8_t *row = list + PERSONKEYS_KIT_HEAD_BYTES + count * sizeof(personkeys_gone);
            row[0] = sort;
            number_put(row + 1, number * STEP);
            count++;
        }
    }
    number_put(list + COUNT_PLACE, count & UINT32_MAX);
    number_put(list + PERSONKEYS_KIT_LAST_PLACE, LAST_NUMBER);
    size_t length = PERSONKEYS_KIT_HEAD_BYTES + count * sizeof(personkeys_gone);
    personkeys_kit_sum(list, length);
    return length;
}

static void t_everybody_erased(ctest_t *test) {
    size_t length = list_all();
    CHECK(test, made_with(PERSONKEYS_NUMBERS, PERSONKEYS_NUMBERS, 0));
    CHECK(test, personkeys_kit_put_list(list, length));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 2u * PERSONKEYS_NUMBERS + LAST_NUMBER);
    check_full(test, personkeys_kit_waiting(LAST_NUMBER + 1));
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_waiting(LAST_NUMBER), PERSONKEYS_KIT_NOW), PERSONKEYS_ERASED);
    CHECK(test, personkeys_kit_put_list(list, length + sizeof(personkeys_gone)));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_E_LIST);
}

static void t_places_come_free(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    uint64_t limit = PERSONKEYS_KIT_NOW + (uint64_t)PERSONKEYS_KEPT_DAYS * PERSONKEYS_KIT_DAY;
    size_t length = list_all();
    CHECK(test, made_with(PERSONKEYS_NUMBERS, PERSONKEYS_NUMBERS, 0) && personkeys_kit_put_list(list, length));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_full(test, personkeys_kit_waiting(LAST_NUMBER + 1));
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(LAST_NUMBER + 1), limit - 1u), PERSONKEYS_E_FULL);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(LAST_NUMBER + 1), limit), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_waiting(LAST_NUMBER), limit), PERSONKEYS_ERASED);
    check_full(test, personkeys_kit_person(1));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, store->count, PERSONKEYS_ROWS - PERSONKEYS_NUMBERS + 1u);
}

static void t_more_than_fit(ctest_t *test) {
    size_t length = list_all();
    CHECK(test, personkeys_kit_fresh() && personkeys_make(personkeys_kit_store(), personkeys_kit_person(1), PERSONKEYS_KIT_NOW) == PERSONKEYS_OK);
    CHECK(test, personkeys_kit_put_list(list, length));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_E_FULL);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(1), PERSONKEYS_KIT_NOW), PERSONKEYS_E_SHUT);
}

CTEST_SUITE("personkeys_limit", {"the_number_after_the_last_is_refused", t_the_last_number},
            {"a_full_store_still_works", t_a_full_store}, {"a_store_with_too_many_rows_does_not_open", t_too_many},
            {"everybody_can_be_erased", t_everybody_erased},
            {"places_of_waiting_keys_come_free", t_places_come_free},
            {"a_list_that_does_not_fit_the_store_keeps_it_shut", t_more_than_fit})
