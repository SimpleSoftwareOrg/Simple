#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personseal/tests/personseal_kit.h"

static const uint8_t sealed_address[] = {
    0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x99, 0x30, 0x1d, 0xc1,
    0x11, 0x26, 0x9b, 0x63, 0x76, 0xaa, 0x8e, 0x61, 0xd6, 0x9f, 0x01, 0xa8, 0x4e, 0xd8, 0x40, 0x38,
    0x0f, 0x85, 0x34, 0xfe, 0x14, 0x3a, 0xa2, 0x2d, 0x70, 0x32, 0x48, 0x37};

static const uint8_t sealed_name[] = {
    0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0xf9, 0x0e, 0x51, 0x19,
    0x40, 0xdf, 0x62, 0x57, 0x71, 0xd6, 0x86, 0xcc, 0x75, 0xdc, 0x92, 0x25, 0x52, 0x27, 0x79, 0x95,
    0x39, 0xe0, 0x48, 0xe2, 0xe5, 0x90, 0x81, 0x7d};

static const uint8_t sealed_machine[] = {
    0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x95, 0x35, 0x1f, 0xe9,
    0x1b, 0x24, 0x8b, 0x21, 0x2c, 0xb8, 0x99, 0x13, 0x4e, 0x4c, 0xd7, 0x66, 0x1d, 0xdb, 0xe8, 0x12,
    0x11, 0xfd, 0x0e, 0xe3, 0x4a, 0x93, 0x88};

static const uint8_t digest_small[] = {
    0xea, 0x70, 0xae, 0x87, 0xec, 0x8e, 0x94, 0x04, 0x13, 0x25, 0x6b, 0x69, 0x79, 0x4d, 0x3f, 0x22,
    0x0e, 0x8f, 0xf4, 0x90, 0xda, 0x6f, 0xf0, 0x49, 0xe9, 0x09, 0xa9, 0x49, 0xd0, 0x1c, 0x19, 0xdc};

static const uint8_t digest_bytes[] = {
    0x0c, 0x3d, 0x00, 0xe6, 0xc3, 0x3d, 0x21, 0x41, 0x6e, 0x86, 0x0d, 0x69, 0x7d, 0xb3, 0x82, 0xd0,
    0x33, 0x67, 0x03, 0x5c, 0xb7, 0x47, 0xd8, 0x6d, 0xe9, 0x8f, 0x1b, 0x08, 0x32, 0xe0, 0x24, 0x0c};

static const uint8_t digest_longest[] = {
    0x24, 0xbb, 0xcd, 0x39, 0xa9, 0x77, 0xb7, 0xcd, 0x7f, 0x83, 0xea, 0x94, 0xdd, 0x22, 0x99, 0x96,
    0x98, 0x0a, 0x91, 0xf1, 0x1d, 0xfe, 0x22, 0xf9, 0xba, 0xce, 0xbe, 0xdc, 0x51, 0x50, 0x32, 0xa6};

typedef struct pinned_row {
    const uint8_t *key;
    personseal_label label;
    core_str_t text;
    core_str_t sealed;
} pinned_row;

static const char machine_words[] = "machine two";

static void check_row(ctest_t *test, const pinned_row *row) {
    uint8_t made[PERSONSEAL_ADDRESS_MOST];
    personseal_room room = {made, sizeof made, 0};
    personseal_key key = {row->key, personseal_kit_nonce};
    CHECK_EQ_I64(test, personseal_seal(key, &row->label, row->text, &room), PERSONSEAL_OK);
    CHECK_EQ_MEM(test, made, room.length, row->sealed.ptr, row->sealed.len);
    CHECK_EQ_I64(test, personseal_open(row->key, &row->label, row->sealed, &room), PERSONSEAL_OK);
    CHECK_EQ_MEM(test, made, room.length, row->text.ptr, row->text.len);
}

static void t_address(ctest_t *test) {
    pinned_row row = {personseal_kit_key,
                      {.key_number = 7, .key_sort = 1, .key_version = 1, .text_sort = 1},
                      core_str_from_cstr("ada@club.example"),
                      personseal_kit_view(sealed_address, sizeof sealed_address)};
    check_row(test, &row);
}

static void t_name(ctest_t *test) {
    pinned_row row = {personseal_kit_other_key,
                      {.key_number = 0x01020304, .key_sort = 2, .key_version = 8, .text_sort = 2},
                      core_str_from_cstr("\xc3\x89va Example"),
                      personseal_kit_view(sealed_name, sizeof sealed_name)};
    check_row(test, &row);
}

static void t_machine(ctest_t *test) {
    pinned_row row = {personseal_kit_key,
                      {.key_number = 0, .key_sort = 1, .key_version = 3, .text_sort = 4},
                      core_str_from_cstr(machine_words),
                      personseal_kit_view(sealed_machine, sizeof sealed_machine)};
    check_row(test, &row);
}

static void t_digests(ctest_t *test) {
    char longest[PERSONSEAL_ADDRESS_MOST];
    uint8_t digest[PERSONSEAL_DIGEST_BYTES];
    memset(longest, 'x', sizeof longest);
    CHECK(test, personseal_digest(personseal_kit_key, core_str_from_cstr("ada@club.example"), digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, digest_small, sizeof digest_small);
    CHECK(test, personseal_digest(personseal_kit_other_key, core_str_from_cstr(" \xc3\x89VA.B@Club.Example"), digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, digest_bytes, sizeof digest_bytes);
    CHECK(test, personseal_digest(personseal_kit_key, (core_str_t){longest, sizeof longest}, digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, digest_longest, sizeof digest_longest);
}

typedef struct pinned_sort {
    uint8_t number;
    size_t most;
} pinned_sort;

static void check_sorts(ctest_t *test, const pinned_sort *sorts, size_t count, uint8_t first) {
    for (size_t place = 0; place < count; place++) {
        CHECK_EQ_U64(test, sorts[place].number, first + place);
        CHECK_EQ_U64(test, personseal_most(sorts[place].number), sorts[place].most);
    }
}

static void t_old_sorts(ctest_t *test) {
    static const pinned_sort sorts[] = {
        {PERSONSEAL_ADDRESS, 254},       {PERSONSEAL_NAME, 128},         {PERSONSEAL_PASSKEY_NAME, 40},
        {PERSONSEAL_KEYRING_NAME, 64},   {PERSONSEAL_NOTICE_TITLE, 96},  {PERSONSEAL_NOTICE_WORDS, 480},
        {PERSONSEAL_ANSWER_NOTE, 2000},  {PERSONSEAL_AGENT_TALK, 4096},  {PERSONSEAL_MESSAGE, 4096},
        {PERSONSEAL_MESSAGE_ANSWER, 16384}};
    CHECK_EQ_U64(test, sizeof sorts / sizeof sorts[0], 10);
    check_sorts(test, sorts, sizeof sorts / sizeof sorts[0], 1);
    CHECK(test, PERSONSEAL_OF_PERSON == 1 && PERSONSEAL_OF_INVITATION == 2 && PERSONSEAL_OF_WAITING == 3);
}

static void t_new_sorts(ctest_t *test) {
    static const pinned_sort sorts[] = {
        {PERSONSEAL_FIRST_LINE, 96},      {PERSONSEAL_QUESTION, 4096}, {PERSONSEAL_REQUEST_WORDS, 16384},
        {PERSONSEAL_STANDING_YES, 500},   {PERSONSEAL_PROOF, 16384},   {PERSONSEAL_REMARK, 2000},
        {PERSONSEAL_REASON, 2048},        {PERSONSEAL_PURSE_NAME, 64}, {PERSONSEAL_FILE_PIECE, 16384}};
    CHECK_EQ_U64(test, 10u + sizeof sorts / sizeof sorts[0], PERSONSEAL_TEXT_SORTS);
    check_sorts(test, sorts, sizeof sorts / sizeof sorts[0], 11);
}

CTEST_SUITE("personseal_pinned", {"the_sealed_address_is_pinned", t_address}, {"the_sealed_name_is_pinned", t_name},
            {"the_sealed_name_of_a_machine_is_pinned", t_machine}, {"the_digests_of_addresses_are_pinned", t_digests},
            {"the_numbers_of_the_old_sorts_are_the_same", t_old_sorts}, {"the_numbers_of_the_new_sorts_are_pinned", t_new_sorts})
