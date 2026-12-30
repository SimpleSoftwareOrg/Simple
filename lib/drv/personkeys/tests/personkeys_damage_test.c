#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum {
    WORDS_PLACE = 32,
    COUNT_LOW = 43,
    FIRST_DIGEST = 48,
    SECOND_DIGEST = 88,
    DIGEST_SPARE = 2,
    DIGEST_KEY = 8,
    ROW = PERSONKEYS_KIT_ROW_BYTES,
    INSTALLATION = PERSONKEYS_KIT_FIRST_ROW,
    PERSON = INSTALLATION + ROW,
    GONE = PERSON + ROW,
    INVITATION = GONE + ROW,
    NUMBER_LOW = 4,
    VERSIONS = 5,
    ROW_DAY = 6,
    SECOND_KEY = PERSONKEYS_KIT_KEYS_PLACE + PERSONSEAL_KEY_BYTES,
    LIST_ROW = PERSONKEYS_KIT_HEAD_BYTES,
    LIST_SECOND = LIST_ROW + 8,
    LIST_LIVES = 5,
    CHANGES_MOST = 2
};

typedef struct damage {
    size_t place;
    uint8_t value;
} damage;

static personkeys_kit_image good;
static uint8_t bytes[PERSONKEYS_KIT_IMAGE_BYTES];
static uint8_t zeros[PERSONKEYS_KIT_IMAGE_BYTES];

static void good_files(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(9), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_invitation(3), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_invitation(4), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&good));
    CHECK_EQ_U64(test, good.book_bytes, INSTALLATION + 5u * ROW);
    CHECK_EQ_U64(test, good.list_bytes, LIST_ROW + 16u);
}

static void check_start(ctest_t *test, personkeys_rc expected) {
    CHECK_EQ_I64(test, personkeys_kit_restart(), expected);
    if (expected == PERSONKEYS_OK) return;
    CHECK_EQ_MEM(test, &personkeys_kit_store()->book, sizeof zeros, zeros, sizeof zeros);
}

static void check_book(ctest_t *test, size_t length, personkeys_rc expected) {
    CHECK(test, personkeys_kit_put_list(good.list, good.list_bytes) && personkeys_kit_put_book(bytes, length));
    check_start(test, expected);
}

static void check_list(ctest_t *test, size_t length, personkeys_rc expected) {
    CHECK(test, personkeys_kit_put_book(good.book, good.book_bytes) && personkeys_kit_put_list(bytes, length));
    check_start(test, expected);
}

static void t_every_byte_of_the_store(ctest_t *test) {
    good_files(test);
    for (size_t place = 0; place < good.book_bytes; place++) {
        memcpy(bytes, good.book, sizeof bytes);
        bytes[place] ^= 1u;
        check_book(test, good.book_bytes, PERSONKEYS_E_STORE);
    }
    memcpy(bytes, good.book, sizeof bytes);
    check_book(test, good.book_bytes, PERSONKEYS_OK);
}

static void t_every_byte_of_the_list(ctest_t *test) {
    good_files(test);
    for (size_t place = 0; place < good.list_bytes; place++) {
        memcpy(bytes, good.list, sizeof bytes);
        bytes[place] ^= 1u;
        check_list(test, good.list_bytes, PERSONKEYS_E_LIST);
    }
    memcpy(bytes, good.list, sizeof bytes);
    check_list(test, good.list_bytes, PERSONKEYS_OK);
}

static void t_every_length(ctest_t *test) {
    good_files(test);
    for (size_t length = 0; length <= good.book_bytes + ROW; length++) {
        if (length == good.book_bytes) continue;
        memcpy(bytes, good.book, sizeof bytes);
        if (length > sizeof(personkeys_head)) personkeys_kit_sum(bytes, length);
        check_book(test, length, PERSONKEYS_E_STORE);
    }
    for (size_t length = 0; length <= good.list_bytes + sizeof(personkeys_gone); length++) {
        if (length == good.list_bytes) continue;
        memcpy(bytes, good.list, sizeof bytes);
        if (length > sizeof(personkeys_head)) personkeys_kit_sum(bytes, length);
        check_list(test, length, PERSONKEYS_E_LIST);
    }
}

static void changed(const uint8_t *file, const damage *changes, size_t length) {
    memcpy(bytes, file, sizeof bytes);
    for (size_t index = 0; index < CHANGES_MOST; index++) {
        if (changes[index].place > 0u) bytes[changes[index].place] = changes[index].value;
    }
    personkeys_kit_sum(bytes, length);
}

static const damage store_damages[][CHANGES_MOST] = {
    {{WORDS_PLACE, 'P'}},
    {{COUNT_LOW, 4}},
    {{COUNT_LOW, 6}},
    {{COUNT_LOW - 2, 1}},
    {{FIRST_DIGEST + 1, 0}},
    {{FIRST_DIGEST + DIGEST_SPARE, 1}},
    {{SECOND_DIGEST + 1, 1}},
    {{SECOND_DIGEST + 1, 2}, {SECOND_DIGEST + DIGEST_SPARE, 1}},
    {{SECOND_DIGEST + DIGEST_KEY, 1}},
    {{INSTALLATION, 2}},
    {{INSTALLATION, 0}},
    {{INSTALLATION + NUMBER_LOW, 1}},
    {{INSTALLATION + VERSIONS, 0}},
    {{INSTALLATION + ROW_DAY, 1}},
    {{PERSON, 0}},
    {{PERSON + NUMBER_LOW, 0}},
    {{PERSON + NUMBER_LOW, 9}},
    {{PERSON + NUMBER_LOW, 10}},
    {{PERSON + VERSIONS, 9}},
    {{PERSON + VERSIONS, 0}},
    {{PERSON + ROW_DAY, 1}},
    {{PERSON + ROW_DAY + 1, 1}},
    {{PERSON + SECOND_KEY, 1}},
    {{PERSON + ROW - 1, 1}},
    {{GONE + PERSONKEYS_KIT_KEYS_PLACE, 1}},
    {{INVITATION + ROW, 4}},
    {{INVITATION, 1}},
};

static void t_store_with_a_right_sum(ctest_t *test) {
    good_files(test);
    for (size_t index = 0; index < sizeof store_damages / sizeof store_damages[0]; index++) {
        changed(good.book, store_damages[index], good.book_bytes);
        check_book(test, good.book_bytes, PERSONKEYS_E_STORE);
    }
    memcpy(bytes, good.book, sizeof bytes);
    bytes[INSTALLATION + VERSIONS] = 0;
    memset(bytes + INSTALLATION + PERSONKEYS_KIT_KEYS_PLACE, 0, PERSONSEAL_KEY_BYTES);
    personkeys_kit_sum(bytes, good.book_bytes);
    check_book(test, good.book_bytes, PERSONKEYS_E_STORE);
    const damage second_key[CHANGES_MOST] = {{SECOND_DIGEST + 1, 2}, {SECOND_DIGEST + DIGEST_KEY, 1}};
    changed(good.book, second_key, good.book_bytes);
    check_book(test, good.book_bytes, PERSONKEYS_OK);
}

static void t_list_with_a_right_sum(ctest_t *test) {
    static const damage damages[][CHANGES_MOST] = {
        {{WORDS_PLACE, 'P'}},
        {{COUNT_LOW, 1}},
            {{LIST_ROW, 0}},
        {{LIST_ROW + NUMBER_LOW, 0}},
        {{LIST_ROW, 2}},
        {{LIST_ROW, 2}, {LIST_ROW + NUMBER_LOW, 4}},
        {{LIST_ROW + LIST_LIVES, 1}},
        {{LIST_SECOND, 4}},
        {{LIST_SECOND + LIST_LIVES + 2, 1}},
    };
    good_files(test);
    for (size_t index = 0; index < sizeof damages / sizeof damages[0]; index++) {
        changed(good.list, damages[index], good.list_bytes);
        check_list(test, good.list_bytes, PERSONKEYS_E_LIST);
    }
}

static void t_one_for_the_other(ctest_t *test) {
    good_files(test);
    memcpy(bytes, good.list, sizeof bytes);
    check_book(test, good.list_bytes, PERSONKEYS_E_STORE);
    memcpy(bytes, good.book, sizeof bytes);
    check_list(test, good.book_bytes, PERSONKEYS_E_LIST);
}

CTEST_SUITE("personkeys_damage", {"every_byte_of_the_store_counts", t_every_byte_of_the_store},
            {"every_byte_of_the_list_counts", t_every_byte_of_the_list},
            {"a_file_of_another_length_is_refused", t_every_length},
            {"an_impossible_store_is_refused_though_its_sum_is_right", t_store_with_a_right_sum},
            {"an_impossible_list_is_refused_though_its_sum_is_right", t_list_with_a_right_sum},
            {"store_and_list_are_not_taken_for_each_other", t_one_for_the_other})
