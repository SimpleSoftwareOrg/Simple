#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

static const char ada_address[] = "ada@club.example";
static const char ada_name[] = "Ada Example";

static personkeys_kit_text versions[PERSONKEYS_VERSIONS];
static uint8_t long_sealed[PERSONSEAL_TEXT_MOST + PERSONSEAL_ADDED_BYTES];
static uint8_t long_text[PERSONSEAL_TEXT_MOST];
static char long_words[PERSONSEAL_TEXT_MOST + 1];

static void ada_sealed(ctest_t *test, personkeys_kit_text *text) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), personkeys_kit_person(7)), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_ADDRESS, ada_address, text), PERSONKEYS_OK);
}

static void check_label(ctest_t *test, const personkeys_kit_text *text, personseal_label label, personkeys_rc expected) {
    static personkeys_kit_text other;
    other = *text;
    other.label = label;
    CHECK_EQ_I64(test, personkeys_kit_open(&other), expected);
    CHECK_EQ_U64(test, personkeys_kit_opened().len, 0);
}

static void t_wrong_version(ctest_t *test) {
    static personkeys_kit_text text;
    ada_sealed(test, &text);
    CHECK_EQ_U64(test, text.label.key_version, 2);
    personseal_label label = text.label;
    label.key_version = 1;
    check_label(test, &text, label, PERSONKEYS_DAMAGED);
    label.key_version = 3;
    check_label(test, &text, label, PERSONKEYS_WRONG_KEY);
    label.key_version = 0;
    check_label(test, &text, label, PERSONKEYS_WRONG_KEY);
    label.key_version = UINT8_MAX;
    check_label(test, &text, label, PERSONKEYS_WRONG_KEY);
    CHECK(test, personkeys_kit_reads(&text, ada_address));
}

static void t_another_person_or_sort(ctest_t *test) {
    static personkeys_kit_text text;
    ada_sealed(test, &text);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), personkeys_kit_person(8)), PERSONKEYS_OK);
    personseal_label label = text.label;
    label.key_number = 8;
    check_label(test, &text, label, PERSONKEYS_DAMAGED);
    label.key_number = 9;
    check_label(test, &text, label, PERSONKEYS_WRONG_KEY);
    label = text.label;
    label.key_sort = PERSONSEAL_OF_INVITATION;
    check_label(test, &text, label, PERSONKEYS_WRONG_KEY);
    label = text.label;
    label.text_sort = PERSONSEAL_NAME;
    check_label(test, &text, label, PERSONKEYS_DAMAGED);
    label.text_sort = 0;
    check_label(test, &text, label, PERSONKEYS_E_ARG);
}

static void t_changed_or_cut(ctest_t *test) {
    static personkeys_kit_text text;
    ada_sealed(test, &text);
    for (size_t place = 0; place < text.length; place++) {
        static personkeys_kit_text other;
        other = text;
        other.sealed[place] ^= 1u;
        CHECK_EQ_I64(test, personkeys_kit_open(&other), PERSONKEYS_DAMAGED);
        other = text;
        other.length = place;
        CHECK_EQ_I64(test, personkeys_kit_open(&other), PERSONKEYS_DAMAGED);
    }
    CHECK(test, personkeys_kit_reads(&text, ada_address));
}

static void check_versions(ctest_t *test) {
    for (uint8_t place = 0; place < PERSONKEYS_VERSIONS; place++) {
        CHECK_EQ_U64(test, versions[place].label.key_version, place + 1);
        CHECK(test, personkeys_kit_reads(&versions[place], ada_name));
    }
}

static void t_older_versions(ctest_t *test) {
    static personkeys_kit_image before;
    static personkeys_kit_image after;
    personkeys_owner ada = personkeys_kit_person(7);
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), ada, PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    for (size_t place = 0; place < PERSONKEYS_VERSIONS; place++) {
        if (place > 0u) CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), ada), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_kit_seal(ada, PERSONSEAL_NAME, ada_name, &versions[place]), PERSONKEYS_OK);
    }
    CHECK(test, personkeys_kit_look(&before));
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), ada), PERSONKEYS_E_FULL);
    CHECK(test, personkeys_kit_look(&after) && personkeys_kit_same(&before, &after));
    check_versions(test);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_versions(test);
}

static void t_sorts(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    for (uint8_t sealed_as = 1; sealed_as <= PERSONSEAL_TEXT_SORTS; sealed_as++) {
        static personkeys_kit_text text;
        CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), sealed_as, ada_name, &text), PERSONKEYS_OK);
        for (uint8_t opened_as = 1; opened_as <= PERSONSEAL_TEXT_SORTS; opened_as++) {
            text.label.text_sort = opened_as;
            CHECK_EQ_I64(test, personkeys_kit_open(&text), opened_as == sealed_as ? PERSONKEYS_OK : PERSONKEYS_DAMAGED);
        }
    }
}

static void t_longest(ctest_t *test) {
    personseal_room sealed = {long_sealed, sizeof long_sealed, 0};
    personseal_room text = {long_text, sizeof long_text, 0};
    memset(long_words, 'w', sizeof long_words);
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    for (uint8_t sort = 1; sort <= PERSONSEAL_TEXT_SORTS; sort++) {
        personseal_label label = {.key_number = 7, .key_sort = PERSONSEAL_OF_PERSON, .text_sort = sort};
        core_str_t words = {long_words, personseal_most(sort)};
        CHECK_EQ_I64(test, personkeys_seal(personkeys_kit_store(), &label, words, &sealed), PERSONKEYS_OK);
        core_str_t view = {(const char *)long_sealed, sealed.length};
        CHECK_EQ_I64(test, personkeys_open(personkeys_kit_store(), &label, view, &text), PERSONKEYS_OK);
        CHECK_EQ_MEM(test, long_text, text.length, words.ptr, words.len);
        words.len++;
        CHECK_EQ_I64(test, personkeys_seal(personkeys_kit_store(), &label, words, &sealed), PERSONKEYS_E_LENGTH);
        CHECK_EQ_U64(test, sealed.length, 0);
    }
}

static void t_same_text_twice(ctest_t *test) {
    static personkeys_kit_text first;
    static personkeys_kit_text second;
    ada_sealed(test, &first);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_ADDRESS, ada_address, &second), PERSONKEYS_OK);
    CHECK(test, memcmp(first.sealed, second.sealed, PERSONSEAL_NONCE_BYTES) != 0);
    CHECK(test, memcmp(first.sealed + PERSONSEAL_NONCE_BYTES, second.sealed + PERSONSEAL_NONCE_BYTES, sizeof ada_address) != 0);
}

static void t_no_random(ctest_t *test) {
    static personkeys_kit_image before;
    static personkeys_kit_image after;
    static personkeys_kit_text text;
    personkeys *store = personkeys_kit_store();
    ada_sealed(test, &text);
    CHECK(test, personkeys_kit_look(&before));
    personkeys_kit_random_fails(true);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(9), PERSONKEYS_KIT_NOW), PERSONKEYS_E_RANDOM);
    CHECK_EQ_I64(test, personkeys_change(store, personkeys_kit_person(7)), PERSONKEYS_E_RANDOM);
    CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_E_RANDOM);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &versions[0]), PERSONKEYS_E_RANDOM);
    CHECK_EQ_U64(test, versions[0].length, 0);
    CHECK(test, personkeys_kit_look(&after) && personkeys_kit_same(&before, &after));
    personkeys_kit_random_fails(false);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(9), PERSONSEAL_NAME, ada_name, &versions[0]), PERSONKEYS_WRONG_KEY);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &versions[0]), PERSONKEYS_OK);
    CHECK_EQ_U64(test, versions[0].label.key_version, 2);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(10), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&after));
    CHECK_EQ_U64(test, after.book_bytes, before.book_bytes + PERSONKEYS_KIT_ROW_BYTES);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
}

static void check_shut(ctest_t *test, personkeys *store) {
    uint8_t bytes[PERSONSEAL_ADDRESS_MOST];
    personseal_room room = {bytes, sizeof bytes, 1};
    personseal_label label = {.key_number = 7, .key_sort = 1, .key_version = 1, .text_sort = 1};
    personkeys_marks marks = {.count = 1};
    core_str_t words = core_str_from_cstr(ada_address);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_change(store, personkeys_kit_person(7)), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_seal(store, &label, words, &room), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_open(store, &label, words, &room), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_digests(store, words, &marks), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_E_SHUT);
    CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_E_SHUT);
    CHECK(test, marks.count == 0u && room.length == 0u && personkeys_erasures(store) == 0u);
}

static void t_shut(ctest_t *test) {
    static const uint8_t zeros[PERSONKEYS_KIT_IMAGE_BYTES];
    CHECK(test, personkeys_kit_fresh());
    personkeys_forget(personkeys_kit_store());
    CHECK_EQ_MEM(test, personkeys_kit_store(), sizeof zeros, zeros, sizeof zeros);
    check_shut(test, personkeys_kit_store());
    check_shut(test, NULL);
    personkeys_forget(NULL);
}

static void t_wrong_arguments(ctest_t *test) {
    uint8_t bytes[PERSONSEAL_ADDRESS_MOST];
    personseal_room room = {bytes, 1, 1};
    static personkeys_kit_text text;
    ada_sealed(test, &text);
    personkeys *store = personkeys_kit_store();
    core_str_t words = core_str_from_cstr(ada_address);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(0), PERSONKEYS_KIT_NOW), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_make(store, (personkeys_owner){.number = 1, .sort = 0}, PERSONKEYS_KIT_NOW), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_make(store, (personkeys_owner){.number = 1, .sort = 4}, PERSONKEYS_KIT_NOW), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_destroy(store, (personkeys_owner){.number = 1, .sort = 4}, PERSONKEYS_KIT_NOW), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_change(store, personkeys_kit_person(9)), PERSONKEYS_WRONG_KEY);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_HELD);
    CHECK_EQ_I64(test, personkeys_seal(store, NULL, words, &room), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_seal(store, &text.label, words, NULL), PERSONKEYS_E_ARG);
    CHECK_EQ_I64(test, personkeys_seal(store, &text.label, words, &room), PERSONKEYS_E_ROOM);
    CHECK_EQ_I64(test, personkeys_seal(store, &text.label, (core_str_t){words.ptr, 0}, &room), PERSONKEYS_E_LENGTH);
    CHECK_EQ_I64(test, personkeys_digests(store, words, NULL), PERSONKEYS_E_ARG);
    CHECK(test, personkeys_kit_reads(&text, ada_address));
}

CTEST_SUITE("personkeys_text", {"a_wrong_version_is_refused", t_wrong_version},
            {"the_text_of_another_person_or_sort_is_refused", t_another_person_or_sort},
            {"a_changed_byte_and_a_cut_text_are_refused", t_changed_or_cut},
            {"older_versions_open_after_a_change", t_older_versions},
            {"a_passkey_name_is_not_a_person_name", t_sorts},
            {"the_longest_text_of_each_sort_and_one_byte_more", t_longest},
            {"the_same_text_is_never_sealed_the_same_way", t_same_text_twice},
            {"without_random_bytes_nothing_changes", t_no_random}, {"a_store_that_is_not_open_does_nothing", t_shut},
            {"wrong_arguments_are_refused", t_wrong_arguments})
