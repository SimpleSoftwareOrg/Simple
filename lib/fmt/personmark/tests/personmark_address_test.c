#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personmark/personmark.h"
#include "lib/fmt/personmark/tests/personmark_kit.h"

enum { TOO_LONG = PERSONMARK_ADDRESS_MAX + 1, FACTORY_NUMBER = 3, SHOP_NUMBER = 4711, BYTE_BITS = 8 };

typedef struct known_person {
    unsigned number;
    const char *address;
} known_person;

static const char ada[] = "ada@club.example";

static bool made_for(const char *address, uint8_t *mark) {
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    return personmark_make(&keys, personmark_kit_version, core_str_from_cstr(address), mark);
}

static bool is_person(const uint8_t *mark, core_str_t address) {
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    return personmark_is(&keys, mark, personmark_kit_version, address);
}

static bool all_zero(const uint8_t *mark) {
    static const uint8_t zeros[PERSONMARK_BYTES];
    return memcmp(mark, zeros, PERSONMARK_BYTES) == 0;
}

static void t_same_address(ctest_t *test) {
    static const known_person factory = {FACTORY_NUMBER, "Ada@Club.Example"};
    static const known_person shop[] = {
        {SHOP_NUMBER, "ada@club.example"}, {SHOP_NUMBER, "ADA@CLUB.EXAMPLE"}, {SHOP_NUMBER, "aDA@cLUB.eXAMPLE"}};
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, made_for(factory.address, mark));
    for (size_t index = 0; index < sizeof shop / sizeof shop[0]; index++) {
        CHECK(test, shop[index].number != factory.number);
        CHECK(test, is_person(mark, core_str_from_cstr(shop[index].address)));
    }
}

static void t_one_byte_changed(ctest_t *test) {
    char address[sizeof ada];
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, made_for(ada, mark));
    memcpy(address, ada, sizeof ada);
    for (size_t place = 0; place + 1u < sizeof ada; place++) {
        address[place] = '!';
        CHECK(test, !is_person(mark, core_str_from_cstr(address)));
        address[place] = ada[place];
    }
    CHECK(test, is_person(mark, core_str_from_cstr(address)));
}

static void t_longer_or_shorter(ctest_t *test) {
    static const char *const others[] = {"ada@club.exampl", "da@club.example", "ada@club.example ", " ada@club.example",
                                         "ada@club.examplee"};
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, made_for(ada, mark));
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, !is_person(mark, core_str_from_cstr(others[index])));
    }
    CHECK(test, !is_person(mark, (core_str_t){ada, sizeof ada}));
}

static void refused(ctest_t *test, core_str_t address, const uint8_t *wrong_mark) {
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    uint8_t mark[PERSONMARK_BYTES];
    memset(mark, 1, sizeof mark);
    CHECK(test, !personmark_make(&keys, personmark_kit_version, address, mark));
    CHECK(test, all_zero(mark));
    CHECK(test, !is_person(mark, address));
    CHECK(test, !is_person(wrong_mark, address));
}

static void t_empty(ctest_t *test) {
    static const uint8_t mark_of_empty[PERSONMARK_BYTES] = {
        0xdb, 0x4b, 0xbc, 0x84, 0xa4, 0x57, 0x9a, 0x6d, 0x75, 0x9f, 0xc4, 0x4c, 0x83, 0xa9, 0x04, 0x2c,
        0x98, 0x34, 0x9d, 0xed, 0x4e, 0x5e, 0xb0, 0x9e, 0x11, 0x76, 0x76, 0x79, 0x15, 0x4d, 0x91, 0xf2};
    refused(test, (core_str_t){"", 0}, mark_of_empty);
    refused(test, (core_str_t){NULL, 0}, mark_of_empty);
    refused(test, (core_str_t){NULL, 1}, mark_of_empty);
}

static void t_length_limit(ctest_t *test) {
    static const uint8_t mark_of_too_long[PERSONMARK_BYTES] = {
        0x63, 0x98, 0x62, 0xf9, 0x5e, 0xca, 0xd1, 0x71, 0x9a, 0xfb, 0x79, 0x9f, 0x20, 0xa3, 0x6b, 0xa4,
        0xdc, 0x18, 0x9b, 0xed, 0x4e, 0xe4, 0xd3, 0x06, 0x72, 0xcd, 0x9b, 0x1d, 0xf6, 0x36, 0x0f, 0xf8};
    char address[TOO_LONG];
    uint8_t mark[PERSONMARK_BYTES];
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    memset(address, 'x', sizeof address);
    CHECK(test, personmark_make(&keys, personmark_kit_version, (core_str_t){address, PERSONMARK_ADDRESS_MAX}, mark));
    CHECK(test, is_person(mark, (core_str_t){address, PERSONMARK_ADDRESS_MAX}));
    CHECK(test, !is_person(mark, (core_str_t){address, TOO_LONG}));
    refused(test, (core_str_t){address, TOO_LONG}, mark_of_too_long);
}

static void t_zeros(ctest_t *test) {
    static const uint8_t zeros[PERSONMARK_BYTES];
    CHECK(test, !is_person(zeros, core_str_from_cstr(ada)));
    CHECK(test, !is_person(zeros, (core_str_t){"", 0}));
}

static void t_other_version(ctest_t *test) {
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    core_str_t address = core_str_from_cstr(ada);
    uint8_t first[PERSONMARK_BYTES];
    uint8_t second[PERSONMARK_BYTES];
    uint8_t version[PERSONMARK_VERSION_BYTES];
    CHECK(test, personmark_make(&keys, personmark_kit_version, address, first));
    CHECK(test, personmark_make(&keys, personmark_kit_next_version, address, second));
    CHECK(test, memcmp(first, second, sizeof first) != 0);
    CHECK(test, !personmark_is(&keys, first, personmark_kit_next_version, address));
    CHECK(test, !personmark_is(&keys, second, personmark_kit_version, address));
    memcpy(version, personmark_kit_version, sizeof version);
    for (size_t place = 0; place < sizeof version; place++) {
        version[place] ^= 1u;
        CHECK(test, !personmark_is(&keys, first, version, address));
        version[place] ^= 1u;
    }
}

static void t_every_bit(ctest_t *test) {
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, made_for(ada, mark));
    for (size_t bit = 0; bit < sizeof mark * BYTE_BITS; bit++) {
        uint8_t mask = 1u;
        mask <<= bit % BYTE_BITS;
        mark[bit / BYTE_BITS] ^= mask;
        CHECK(test, !is_person(mark, core_str_from_cstr(ada)));
        mark[bit / BYTE_BITS] ^= mask;
    }
    CHECK(test, is_person(mark, core_str_from_cstr(ada)));
}

static void t_nothing_given(ctest_t *test) {
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    core_str_t address = core_str_from_cstr(ada);
    uint8_t mark[PERSONMARK_BYTES];
    CHECK(test, !personmark_make(&keys, personmark_kit_version, address, NULL));
    CHECK(test, !personmark_make(&keys, NULL, address, mark));
    CHECK(test, all_zero(mark));
    CHECK(test, !personmark_is(&keys, NULL, personmark_kit_version, address));
    CHECK(test, !personmark_is(&keys, mark, NULL, address));
}

CTEST_SUITE("personmark_address",
            {"the_same_address_is_the_same_person_in_two_applications", t_same_address},
            {"another_address_is_never_the_person_one_byte_changed", t_one_byte_changed},
            {"another_address_is_never_the_person_longer_or_shorter", t_longer_or_shorter},
            {"another_address_is_never_the_person_empty", t_empty},
            {"another_address_is_never_the_person_255_bytes", t_length_limit},
            {"a_mark_of_zeros_is_nobody", t_zeros},
            {"the_mark_of_one_version_fits_no_other", t_other_version},
            {"every_bit_of_the_mark_counts", t_every_bit},
            {"nothing_given_is_nobody", t_nothing_given})
