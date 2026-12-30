#include "ctest/ctest.h"
#include "lib/fmt/personmark/personmark.h"
#include "lib/fmt/personmark/tests/personmark_kit.h"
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
    {TEXT("ada@club.example"), TEXT("ada@club.example "), false},
    {TEXT(" ada@club.example"), TEXT("ada@club.example"), false},
    {TEXT("ada@club.example"), TEXT("ada@club.exampl"), false},
    {TEXT("a\0B"), TEXT("a\0b"), true},
    {TEXT("a\0b"), TEXT("a\0c"), false},
    {TEXT("\xc3\xa9VA@club.example"), TEXT("\xc3\xa9va@club.example"), true},
    {TEXT("\xc3\x89va@club.example"), TEXT("\xc3\xa9va@club.example"), false},
    {TEXT("\xc3\x89VA@club.example"), TEXT("\xc3\xa9va@club.example"), false},
    {TEXT(""), TEXT("a"), false},
};

static bool same_person(core_str_t left, core_str_t right) {
    personmark_keys keys = personmark_kit_keys(personmark_kit_old_key, NULL);
    uint8_t mark[PERSONMARK_BYTES];
    return personmark_make(&keys, personmark_kit_version, left, mark) &&
           personmark_is(&keys, mark, personmark_kit_version, right);
}

static void t_table(ctest_t *test) {
    for (size_t index = 0; index < sizeof door_rows / sizeof door_rows[0]; index++) {
        const door_row *row = &door_rows[index];
        CHECK(test, caller_email_equal(row->left, row->right) == row->equal);
        CHECK(test, same_person(row->left, row->right) == row->equal);
        CHECK(test, same_person(row->right, row->left) == row->equal);
    }
}

static void t_every_byte(ctest_t *test) {
    for (unsigned value = 0; value < BYTE_VALUES; value++) {
        char left = (char)value;
        char right = (char)(value ^ LETTER_BIT);
        core_str_t one = {&left, 1u};
        core_str_t two = {&right, 1u};
        bool letter = (value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z');
        CHECK(test, same_person(one, one));
        CHECK(test, same_person(one, two) == letter);
        CHECK(test, caller_email_equal(one, two) == letter);
    }
}

static void t_two_empty(ctest_t *test) {
    core_str_t empty = {"", 0u};
    CHECK(test, caller_email_equal(empty, empty));
    CHECK(test, !same_person(empty, empty));
}

CTEST_SUITE("personmark_door", {"equal_here_is_equal_at_the_front_door", t_table},
            {"every_byte_is_equal_as_at_the_front_door", t_every_byte},
            {"two_empty_addresses_are_equal_only_at_the_front_door", t_two_empty})
