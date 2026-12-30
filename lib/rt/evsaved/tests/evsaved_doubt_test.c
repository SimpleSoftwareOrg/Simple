#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evsaved/tests/evsaved_kit.h"

enum { SMALL = EVSAVED_KIT_SMALL_BYTES, PART = 128, END = 208, EMPTY = 72 };

typedef struct lie {
    uint32_t place;
    uint32_t width;
    uint64_t value;
} lie;

static unsigned char honest[SMALL + 1];

static evsaved_rc judged_small(uint32_t count, uint32_t key_first) {
    evsaved saved;
    evsaved_head found;
    if (!evsaved_kit_store(0, count)) return EVSAVED_IO;
    return evsaved_kit_look(&saved, key_first, &found);
}

static bool honest_small(void) {
    if (!evsaved_kit_make_small()) return false;
    memcpy(honest, evsaved_kit_image(), SMALL);
    return true;
}

static void t_one_changed_byte_makes_it_unusable(ctest_t *test) {
    unsigned char *image = evsaved_kit_image();
    CHECK(test, honest_small());
    for (uint32_t place = 0; place < SMALL; place++) {
        image[place] = honest[place] ^ 0x01u;
        CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_NONE);
        image[place] = honest[place] ^ 0x80u;
        CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_NONE);
        image[place] = honest[place];
    }
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_OK);
}

static void t_a_cut_file_is_not_usable(ctest_t *test) {
    CHECK(test, honest_small());
    for (uint32_t count = 0; count < SMALL; count++) CHECK_EQ_U64(test, judged_small(count, 1), EVSAVED_NONE);
    CHECK_EQ_U64(test, judged_small(SMALL + 1, 1), EVSAVED_NONE);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_OK);
}

static void t_another_program_key_is_not_usable(ctest_t *test) {
    evsaved saved;
    evsaved_head found = evsaved_kit_head(1, 1, 1);
    CHECK(test, evsaved_kit_make_small());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 2, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, found.offset + found.group + found.records + found.group_crc + found.parts + found.key[0], 0);
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    found.key[EVSAVED_KEY_BYTES - 1] ^= 0x80u;
    CHECK_EQ_U64(test, evsaved_find(&saved, found.key, &found), EVSAVED_NONE);
}

static void t_another_version_is_not_usable(ctest_t *test) {
    CHECK(test, evsaved_kit_make_small());
    evsaved_kit_lay(8, 2, 4);
    evsaved_kit_seal(SMALL);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_NONE);
    evsaved_kit_lay(8, 1, 4);
    evsaved_kit_seal(SMALL);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_OK);
}

static evsaved_rc sealed_with(const lie *first, const lie *second) {
    memcpy(evsaved_kit_image(), honest, SMALL);
    evsaved_kit_lay(first->place, first->value, first->width);
    evsaved_kit_lay(second->place, second->value, second->width);
    evsaved_kit_seal(SMALL);
    return judged_small(SMALL, 1);
}

static void t_a_sealed_lie_is_not_usable(ctest_t *test) {
    static const lie LIES[] = {
        {PART + 48, 8, UINT64_MAX}, {PART + 48, 8, UINT64_MAX - 6u}, {PART + 48, 8, EVSAVED_PART_MOST + 1u}, {PART + 48, 8, 9},
        {PART + 56, 4, 1},          {PART + 60, 4, 1},               {PART, 3, 0},                           {PART + 4, 1, 'd'},
        {END + 16, 4, 2},           {80, 1, 1},                      {END + 8, 8, 241},                      {END + 24, 4, 1},
        {12, 4, 64},                {123, 1, 1},                     {PART + 47, 1, 'z'},                    {END, 1, 'x'},
    };
    static const uint64_t PARTS[] = {0, 2, 513};
    static const lie NOTHING = {0, 0, 0};
    CHECK(test, honest_small());
    CHECK_EQ_U64(test, sealed_with(&NOTHING, &NOTHING), EVSAVED_OK);
    for (uint32_t index = 0; index < sizeof LIES / sizeof LIES[0]; index++) {
        CHECK_EQ_U64(test, sealed_with(&LIES[index], &NOTHING), EVSAVED_NONE);
    }
    for (uint32_t index = 0; index < sizeof PARTS / sizeof PARTS[0]; index++) {
        CHECK_EQ_U64(test, sealed_with(&(lie){36, 4, PARTS[index]}, &(lie){END + 16, 4, PARTS[index]}), EVSAVED_NONE);
    }
}

static void t_a_sealed_name_without_an_end_is_not_usable(ctest_t *test) {
    CHECK(test, evsaved_kit_make_small());
    memset(evsaved_kit_image() + PART, 'a', EVSAVED_NAME_MOST);
    evsaved_kit_seal(SMALL);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_OK);
    evsaved_kit_image()[PART + EVSAVED_NAME_MOST] = 'a';
    evsaved_kit_seal(SMALL);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_NONE);
}

static void t_a_length_that_rounds_up_to_nothing_is_not_usable(ctest_t *test) {
    CHECK(test, evsaved_kit_make_three());
    evsaved_kit_seal(EVSAVED_KIT_THREE_BYTES);
    CHECK_EQ_U64(test, judged_small(EVSAVED_KIT_THREE_BYTES, 1), EVSAVED_OK);
    evsaved_kit_lay(PART + 48, UINT64_MAX - 6u, 8);
    evsaved_kit_seal(EVSAVED_KIT_THREE_BYTES);
    CHECK_EQ_U64(test, judged_small(EVSAVED_KIT_THREE_BYTES, 1), EVSAVED_NONE);
}

static void t_a_file_cut_after_the_look_is_not_usable(ctest_t *test) {
    evsaved_head found;
    evsaved saved;
    uint32_t count = 1;
    CHECK(test, evsaved_kit_make_small());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    CHECK_EQ_U64(test, simfs_truncate(evsaved_kit_disk(), core_str_from_cstr("saved.0"), END), PORTS_KFS_OK);
    CHECK(test, evsaved_kit_holds(&saved, evsaved_kit_small()));
    CHECK_EQ_U64(test, simfs_truncate(evsaved_kit_disk(), core_str_from_cstr("saved.0"), END - 1), PORTS_KFS_OK);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, evsaved_kit_small()->name, (evsaved_room){honest, 3}, &count), EVSAVED_NONE);
    CHECK_EQ_U64(test, count, 0);
}

static void t_an_end_of_another_head_is_not_usable(ctest_t *test) {
    CHECK(test, evsaved_kit_make_small());
    evsaved_kit_lay(24, 8, 8);
    evsaved_kit_lay(124, evsaved_kit_sum(evsaved_kit_image(), 124), 4);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_NONE);
    evsaved_kit_seal(SMALL);
    CHECK_EQ_U64(test, judged_small(SMALL, 1), EVSAVED_OK);
}

static uint32_t image_of(uint32_t parts) {
    unsigned char *image = evsaved_kit_image();
    uint32_t end = PART + parts * EMPTY;
    evsaved_kit_lay(36, parts, 4);
    evsaved_kit_lay(124, evsaved_kit_sum(image, 124), 4);
    memset(image + PART, 0, EVSAVED_KIT_IMAGE_BYTES - PART);
    for (uint32_t index = 0; index < parts; index++) {
        uint32_t place = PART + index * EMPTY;
        image[place] = 'p';
        evsaved_kit_lay(place + 56u, index, 4);
        evsaved_kit_lay(place + 64u, evsaved_kit_sum(image + place, 64), 4);
    }
    memcpy(image + end, "evsaved.", 8);
    evsaved_kit_lay(end + 8u, end + 32u, 8);
    evsaved_kit_lay(end + 16u, parts, 4);
    evsaved_kit_lay(end + 20u, evsaved_kit_sum(image, 124), 4);
    evsaved_kit_lay(end + 28u, evsaved_kit_sum(image + end, 28), 4);
    return end + 32u;
}

static void t_one_part_too_many_is_not_usable(ctest_t *test) {
    CHECK(test, evsaved_kit_make_small());
    CHECK_EQ_U64(test, judged_small(image_of(EVSAVED_PARTS_MOST), 1), EVSAVED_OK);
    CHECK_EQ_U64(test, judged_small(image_of(EVSAVED_PARTS_MOST + 1), 1), EVSAVED_NONE);
}

static void t_a_disk_that_does_not_answer(ctest_t *test) {
    evsaved_head head = evsaved_kit_head(EVSAVED_KIT_GROUP, 0, 1);
    evsaved_head found;
    evsaved saved;
    uint32_t count = 0;
    CHECK(test, evsaved_kit_make_three());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    CHECK(test, evsaved_kit_fault(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_IO);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, core_str_from_cstr("empty"), (evsaved_room){NULL, 0}, &count), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_NONE);
    CHECK(test, simfs_revive(evsaved_kit_disk()));
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_OK);
}

static void t_a_part_that_is_not_there(ctest_t *test) {
    static const char *const OTHERS[] = {"other", "lon", "longer"};
    static const char LONG_NAME[] = "123456789012345678901234567890123456789012345678";
    evsaved_room room = {evsaved_kit_image(), EVSAVED_KIT_IMAGE_BYTES};
    evsaved_head found;
    evsaved saved;
    uint32_t count = 1;
    CHECK(test, evsaved_kit_make_three());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    for (uint32_t index = 0; index < 3u; index++) {
        CHECK_EQ_U64(test, evsaved_read_part(&saved, core_str_from_cstr(OTHERS[index]), room, &count), EVSAVED_NONE);
        CHECK_EQ_U64(test, count, 0);
    }
    CHECK_EQ_U64(test, evsaved_read_part(&saved, (core_str_t){LONG_NAME, 0}, room, &count), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, (core_str_t){LONG_NAME, 48}, room, &count), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, (core_str_t){LONG_NAME, 47}, room, &count), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, core_str_from_cstr("empty"), (evsaved_room){NULL, 1}, &count), EVSAVED_ARG);
    CHECK(test, evsaved_kit_holds(&saved, &evsaved_kit_three()[1]));
}

static void t_a_part_that_changed_after_the_look(ctest_t *test) {
    evsaved_head found;
    evsaved saved;
    CHECK(test, evsaved_kit_make_three());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    evsaved_kit_image()[300] ^= 0x01u;
    CHECK(test, evsaved_kit_store(0, EVSAVED_KIT_THREE_BYTES));
    CHECK(test, evsaved_kit_holds(&saved, &evsaved_kit_three()[0]));
    CHECK(test, !evsaved_kit_holds(&saved, &evsaved_kit_three()[1]));
    CHECK(test, evsaved_kit_holds(&saved, &evsaved_kit_three()[2]));
}

CTEST_SUITE("evsaved_doubt",
            {"one_changed_byte_makes_it_unusable", t_one_changed_byte_makes_it_unusable},
            {"a_cut_file_is_not_usable", t_a_cut_file_is_not_usable},
            {"another_program_key_is_not_usable", t_another_program_key_is_not_usable},
            {"another_version_is_not_usable", t_another_version_is_not_usable},
            {"a_sealed_lie_is_not_usable", t_a_sealed_lie_is_not_usable},
            {"a_sealed_name_without_an_end_is_not_usable", t_a_sealed_name_without_an_end_is_not_usable},
            {"a_length_that_rounds_up_to_nothing_is_not_usable", t_a_length_that_rounds_up_to_nothing_is_not_usable},
            {"a_file_cut_after_the_look_is_not_usable", t_a_file_cut_after_the_look_is_not_usable},
            {"an_end_of_another_head_is_not_usable", t_an_end_of_another_head_is_not_usable},
            {"one_part_too_many_is_not_usable", t_one_part_too_many_is_not_usable},
            {"a_disk_that_does_not_answer", t_a_disk_that_does_not_answer},
            {"a_part_that_is_not_there", t_a_part_that_is_not_there},
            {"a_part_that_changed_after_the_look", t_a_part_that_changed_after_the_look})
