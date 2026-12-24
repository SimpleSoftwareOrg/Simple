#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personseal/tests/personseal_kit.h"
#include "lib/view/caller/caller.h"

enum { BYTE_VALUES = 256, LETTER_BIT = 0x20 };

typedef struct door_row {
    core_str_t left;
    core_str_t right;
    bool equal;
} door_row;

#define TEXT(words) {(words), sizeof(words) - 1u}

static const door_row door_rows[] = {
    {TEXT("Ada@Club.Example"), TEXT("ada@club.example"), true},
    {TEXT("ADA@CLUB.EXAMPLE"), TEXT("ada@club.example"), true},
    {TEXT("ada@club.example"), TEXT("ada@club.example"), true},
    {TEXT("AZ@[`{az"), TEXT("az@[`{AZ"), true},
    {TEXT("ada@club.example"), TEXT("ada@club.exampla"), false},
    {TEXT("ada@club.example"), TEXT("ada@club.exampl"), false},
    {TEXT("a\0B"), TEXT("a\0b"), true},
    {TEXT("a\0b"), TEXT("a\0c"), false},
    {TEXT("\xc3\xa9VA@club.example"), TEXT("\xc3\xa9va@club.example"), true},
    {TEXT("\xc3\x89va@club.example"), TEXT("\xc3\xa9va@club.example"), false},
    {TEXT("\xc3\x89VA@club.example"), TEXT("\xc3\xa9va@club.example"), false},
    {TEXT(""), TEXT("a"), false},
    {TEXT("ada @club.example"), TEXT("ada@club.example"), false},
};

static const door_row blank_rows[] = {
    {TEXT("ada@club.example"), TEXT("ada@club.example "), true},
    {TEXT(" ada@club.example"), TEXT("ada@club.example"), true},
    {TEXT("\t\r\n ada@club.example \v\f"), TEXT("ADA@club.example"), true},
    {TEXT("ada@club.example\0"), TEXT("ada@club.example"), false},
};

static bool same_person(core_str_t left, core_str_t right) {
    uint8_t first[PERSONSEAL_DIGEST_BYTES];
    uint8_t second[PERSONSEAL_DIGEST_BYTES];
    bool made = personseal_digest(personseal_kit_key, left, first) && personseal_digest(personseal_kit_key, right, second);
    return made && memcmp(first, second, sizeof first) == 0;
}

static bool door_equal(const door_row *row) {
    return caller_email_equal(core_str_trim(row->left), core_str_trim(row->right));
}

static void t_table(ctest_t *test) {
    for (size_t index = 0; index < sizeof door_rows / sizeof door_rows[0]; index++) {
        const door_row *row = &door_rows[index];
        CHECK(test, caller_email_equal(row->left, row->right) == row->equal);
        CHECK(test, same_person(row->left, row->right) == row->equal);
        CHECK(test, same_person(row->right, row->left) == row->equal);
    }
}

static void t_blanks(ctest_t *test) {
    for (size_t index = 0; index < sizeof blank_rows / sizeof blank_rows[0]; index++) {
        const door_row *row = &blank_rows[index];
        CHECK(test, !caller_email_equal(row->left, row->right));
        CHECK(test, door_equal(row) == row->equal);
        CHECK(test, same_person(row->left, row->right) == row->equal);
    }
}

static void t_every_byte(ctest_t *test) {
    for (unsigned value = 0; value < BYTE_VALUES; value++) {
        char left[] = {'a', (char)value, 'a'};
        char right[] = {'a', (char)(value ^ LETTER_BIT), 'a'};
        core_str_t one = {left, sizeof left};
        core_str_t two = {right, sizeof right};
        CHECK(test, same_person(one, one));
        CHECK(test, same_person(one, two) == caller_email_equal(one, two));
    }
}

static void check_nobody(ctest_t *test, const uint8_t *key, core_str_t address) {
    static const uint8_t zeros[PERSONSEAL_DIGEST_BYTES];
    uint8_t digest[PERSONSEAL_DIGEST_BYTES];
    memset(digest, 1, sizeof digest);
    CHECK(test, !personseal_digest(key, address, digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, zeros, sizeof zeros);
}

static void t_nobody(ctest_t *test) {
    char address[PERSONSEAL_ADDRESS_MOST + 2];
    uint8_t digest[PERSONSEAL_DIGEST_BYTES];
    memset(address, 'x', sizeof address);
    check_nobody(test, personseal_kit_key, core_str_from_cstr(""));
    check_nobody(test, personseal_kit_key, core_str_from_cstr(" \t "));
    check_nobody(test, personseal_kit_key, (core_str_t){NULL, 1});
    check_nobody(test, NULL, core_str_from_cstr("ada@club.example"));
    check_nobody(test, personseal_kit_key, (core_str_t){address, PERSONSEAL_ADDRESS_MOST + 1});
    address[0] = ' ';
    address[sizeof address - 1u] = ' ';
    CHECK(test, personseal_digest(personseal_kit_key, (core_str_t){address, sizeof address}, digest));
    CHECK(test, !personseal_digest(personseal_kit_key, core_str_from_cstr("ada@club.example"), NULL));
}

static void t_another_key(ctest_t *test) {
    core_str_t address = core_str_from_cstr("ada@club.example");
    uint8_t first[PERSONSEAL_DIGEST_BYTES];
    uint8_t second[PERSONSEAL_DIGEST_BYTES];
    CHECK(test, personseal_digest(personseal_kit_key, address, first));
    CHECK(test, personseal_digest(personseal_kit_other_key, address, second));
    CHECK(test, memcmp(first, second, sizeof first) != 0);
}

CTEST_SUITE("personseal_digest", {"one_address_has_one_digest", t_table},
            {"blanks_around_an_address_do_not_count", t_blanks},
            {"every_byte_is_equal_as_at_the_front_door", t_every_byte},
            {"no_address_and_one_of_255_bytes_are_nobody", t_nobody},
            {"another_key_gives_another_digest", t_another_key})
