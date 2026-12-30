#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxargs/tests/boxargskit.h"

static char *const command[] = {"/program", NULL};

static boxargs box;
static boxargs_list list;
static char store[BOXARGS_STORE];
static char letters[BOXARGS_LETTERS + 1];
static char *many[BOXARGS_COMMAND + 2];
static char names[BOXARGS_MOUNTS][8];

static boxargs_refusal refused(void) {
    static const boxargs_list zeros;
    uint8_t digest[BOXARGS_DIGEST_BYTES];
    boxargs_refusal refusal;
    memset(&list, 1, sizeof list);
    refusal = boxargs_make(&list, &box, command, NULL);
    if (refusal != BOXARGS_FINE && memcmp(&list, &zeros, sizeof zeros) != 0) {
        return BOXARGS_FINE;
    }
    return boxargs_digest(&box, store, digest) == refusal ? refusal : BOXARGS_NO_HASH;
}

static boxargs_refusal with_second(uint32_t outer, char *outer_place, uint32_t inner, char *inner_place) {
    boxargskit_bare(&box);
    box.mounts[0] = (boxargs_mount){.from = "/srv/outer", .to = outer_place, .access = outer};
    box.mounts[1] = (boxargs_mount){.from = "/srv/inner", .to = inner_place, .access = inner};
    for (size_t place = 0; place < 2u; place++) {
        if (box.mounts[place].access == BOXARGS_MEMORY) {
            box.mounts[place].from = NULL;
            box.mounts[place].size = 4096;
        }
    }
    box.mount_count = 2;
    return refused();
}

static void t_writable_inside_read_only_and_never_the_other_way(ctest_t *test) {
    CHECK_EQ_U64(test, with_second(BOXARGS_READ_ONLY, "/a", BOXARGS_WRITABLE, "/a/b"), BOXARGS_FINE);
    CHECK_EQ_U64(test, with_second(BOXARGS_READ_ONLY, "/a", BOXARGS_MEMORY, "/a/b"), BOXARGS_FINE);
    CHECK_EQ_U64(test, with_second(BOXARGS_READ_ONLY, "/a", BOXARGS_READ_ONLY, "/a/b"), BOXARGS_FINE);
    CHECK_EQ_U64(test, with_second(BOXARGS_WRITABLE, "/a", BOXARGS_WRITABLE, "/a/b"), BOXARGS_FINE);
    CHECK_EQ_U64(test, with_second(BOXARGS_WRITABLE, "/a", BOXARGS_READ_ONLY, "/a/b"), BOXARGS_READ_ONLY_INSIDE_WRITABLE);
    CHECK_EQ_U64(test, with_second(BOXARGS_MEMORY, "/a", BOXARGS_READ_ONLY, "/a/b/c"), BOXARGS_READ_ONLY_INSIDE_WRITABLE);
    CHECK_EQ_U64(test, with_second(BOXARGS_READ_ONLY, "/a/b", BOXARGS_WRITABLE, "/a"), BOXARGS_READ_ONLY_INSIDE_WRITABLE);
    CHECK_EQ_U64(test, with_second(BOXARGS_WRITABLE, "/a", BOXARGS_READ_ONLY, "/ab"), BOXARGS_FINE);
}

static void t_a_read_only_mount_two_levels_down_is_found(ctest_t *test) {
    (void)with_second(BOXARGS_WRITABLE, "/a", BOXARGS_WRITABLE, "/a-b");
    box.mounts[2] = (boxargs_mount){.from = "/srv/deep", .to = "/a/b/c", .access = BOXARGS_READ_ONLY};
    box.mount_count = 3;
    CHECK_EQ_U64(test, refused(), BOXARGS_READ_ONLY_INSIDE_WRITABLE);
}

static void t_one_place_or_name_twice_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, with_second(BOXARGS_READ_ONLY, "/a", BOXARGS_READ_ONLY, "/a"), BOXARGS_PLACE_TWICE);
    CHECK_EQ_U64(test, with_second(BOXARGS_WRITABLE, "/a", BOXARGS_READ_ONLY, "/a"), BOXARGS_PLACE_TWICE);
    boxargskit_step(&box);
    box.pairs[2].name = "SOURCE_DATE_EPOCH";
    CHECK_EQ_U64(test, refused(), BOXARGS_NAME_TWICE);
}

static void t_a_path_that_climbs_is_refused(ctest_t *test) {
    static char *const paths[] = {NULL, "", "a", "a/b", "./a", "../a", "/..", "/.", "/a/..", "/a/../b", "/a/./b", "/a/.", "//", "//a", "/a//b", "/a/"};
    for (size_t place = 0; place < sizeof paths / sizeof paths[0]; place++) {
        boxargskit_bare(&box);
        box.work = paths[place];
        CHECK_EQ_U64(test, refused(), BOXARGS_NO_PATH);
        boxargskit_bare(&box);
        box.mounts[0].from = paths[place];
        CHECK_EQ_U64(test, refused(), BOXARGS_NO_PATH);
        boxargskit_bare(&box);
        box.mounts[0].to = paths[place];
        CHECK_EQ_U64(test, refused(), BOXARGS_NO_PATH);
    }
    boxargskit_bare(&box);
    box.mounts[0].from = "/a/..b/...";
    CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
}

static void t_the_root_and_the_processes_are_no_mounts(ctest_t *test) {
    static char *const paths[] = {"/", "/proc", "/proc/1/root"};
    for (size_t place = 0; place < sizeof paths / sizeof paths[0]; place++) {
        boxargskit_bare(&box);
        box.mounts[0].from = paths[place];
        CHECK_EQ_U64(test, refused(), BOXARGS_RESERVED_PATH);
        boxargskit_bare(&box);
        box.mounts[0].to = paths[place];
        CHECK_EQ_U64(test, refused(), BOXARGS_RESERVED_PATH);
    }
    boxargskit_bare(&box);
    box.mounts[0].to = "/process";
    CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
}

static void t_only_a_folder_in_memory_has_a_size(ctest_t *test) {
    boxargskit_bare(&box);
    box.mounts[0].size = 1;
    CHECK_EQ_U64(test, refused(), BOXARGS_SIZE_AND_ACCESS_DIFFER);
    box.mounts[0].access = BOXARGS_MEMORY;
    CHECK_EQ_U64(test, refused(), BOXARGS_SIZE_AND_ACCESS_DIFFER);
    box.mounts[0].from = NULL;
    CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
    box.mounts[0].size = 0;
    CHECK_EQ_U64(test, refused(), BOXARGS_SIZE_AND_ACCESS_DIFFER);
    box.mounts[0].size = INT64_MAX;
    CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
    box.mounts[0].size++;
    CHECK_EQ_U64(test, refused(), BOXARGS_SIZE_AND_ACCESS_DIFFER);
}

static void t_every_limit_must_be_named(ctest_t *test) {
    static const size_t limits[] = {
        offsetof(boxargs_limits, cpu_ms), offsetof(boxargs_limits, wall_ms), offsetof(boxargs_limits, memory_bytes),
        offsetof(boxargs_limits, processes), offsetof(boxargs_limits, open_files),
    };
    for (size_t place = 0; place < sizeof limits / sizeof limits[0]; place++) {
        boxargskit_bare(&box);
        CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
        memset((char *)&box.limits + limits[place], 0, sizeof(uint64_t));
        CHECK_EQ_U64(test, refused(), BOXARGS_NO_LIMIT);
    }
}

static void t_a_name_is_letters_digits_and_lines(ctest_t *test) {
    static char *const wrong[] = {NULL, "", "A=B", "1A", "A B", "A-B", "BASH_FUNC_a%%", "A\n"};
    boxargskit_step(&box);
    for (size_t place = 0; place < sizeof wrong / sizeof wrong[0]; place++) {
        box.pairs[1].name = wrong[place];
        CHECK_EQ_U64(test, refused(), BOXARGS_NO_NAME);
    }
    box.pairs[1].name = "_a1";
    CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
    box.pairs[1].value = NULL;
    CHECK_EQ_U64(test, refused(), BOXARGS_NO_NAME);
}

static void fill_names(void) {
    for (uint32_t place = 0; place < BOXARGS_MOUNTS; place++) {
        memcpy(names[place], "/n_aa", sizeof "/n_aa");
        names[place][3] = "abcdefgh"[place / 8u];
        names[place][4] = "abcdefgh"[place % 8u];
    }
}

static void fill_box(void) {
    fill_names();
    boxargskit_bare(&box);
    for (uint32_t place = 0; place < BOXARGS_MOUNTS; place++) {
        box.mounts[place] = (boxargs_mount){.to = names[place], .size = INT64_MAX, .access = BOXARGS_MEMORY};
        box.pairs[place] = (boxargs_pair){names[place] + 1, ""};
    }
    box.limits = (boxargs_limits){UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX};
    box.mount_count = BOXARGS_MOUNTS;
    box.pair_count = BOXARGS_PAIRS;
}

static void t_the_largest_box_fits(ctest_t *test) {
    size_t used = 1u + (size_t)BOXARGS_MOUNTS * 5u + (size_t)BOXARGS_PAIRS * 4u;
    size_t mounts;
    fill_box();
    memset(letters, 'a', sizeof letters);
    letters[BOXARGS_LETTERS - used] = '\0';
    box.pairs[0].value = letters;
    CHECK_EQ_U64(test, refused(), BOXARGS_FINE);
    CHECK(test, boxargskit_is_sealed(&list, &mounts));
    CHECK_EQ_U64(test, mounts, BOXARGS_MOUNTS);
    box.work = "/a";
    CHECK_EQ_U64(test, refused(), BOXARGS_TOO_LONG);
}

static void t_one_too_many_is_refused(ctest_t *test) {
    fill_box();
    box.mount_count++;
    CHECK_EQ_U64(test, refused(), BOXARGS_TOO_MANY);
    fill_box();
    box.pair_count++;
    CHECK_EQ_U64(test, refused(), BOXARGS_TOO_MANY);
}

static void t_a_command_has_one_word_or_more(ctest_t *test) {
    static char *const nothing[] = {NULL};
    static char *const empty[] = {"", NULL};
    boxargskit_bare(&box);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, NULL, NULL), BOXARGS_NO_COMMAND);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, nothing, NULL), BOXARGS_NO_COMMAND);
    CHECK_EQ_U64(test, boxargs_make(&list, &box, empty, NULL), BOXARGS_NO_COMMAND);
    for (size_t place = 0; place < BOXARGS_COMMAND; place++) {
        many[place] = "word";
    }
    CHECK_EQ_U64(test, boxargs_make(&list, &box, many, NULL), BOXARGS_FINE);
    CHECK_EQ_STR(test, list.words[list.count - BOXARGS_COMMAND - 1u], "--");
    many[BOXARGS_COMMAND] = "word";
    CHECK_EQ_U64(test, boxargs_make(&list, &box, many, NULL), BOXARGS_TOO_MANY);
    CHECK_EQ_U64(test, list.count, 0);
}

static void t_a_failed_descriptor_is_not_a_box_without_a_filter(ctest_t *test) {
    static const int32_t wrong[] = {INT32_MIN, -1, 0, 2};
    static const int32_t first = 3;
    boxargskit_bare(&box);
    for (size_t place = 0; place < sizeof wrong / sizeof wrong[0]; place++) {
        CHECK_EQ_U64(test, boxargs_make(&list, &box, command, &wrong[place]), BOXARGS_NO_FILTER);
        CHECK_EQ_U64(test, list.count, 0);
    }
    CHECK_EQ_U64(test, boxargs_make(&list, &box, command, &first), BOXARGS_FINE);
    CHECK_EQ_STR(test, list.words[boxargskit_find(&list, "--seccomp") + 1u], "3");
}

CTEST_SUITE("boxargs_refusal",
            {"writable_inside_read_only_and_never_the_other_way", t_writable_inside_read_only_and_never_the_other_way},
            {"a_read_only_mount_two_levels_down_is_found", t_a_read_only_mount_two_levels_down_is_found},
            {"one_place_or_name_twice_is_refused", t_one_place_or_name_twice_is_refused},
            {"a_path_that_climbs_is_refused", t_a_path_that_climbs_is_refused},
            {"the_root_and_the_processes_are_no_mounts", t_the_root_and_the_processes_are_no_mounts},
            {"only_a_folder_in_memory_has_a_size", t_only_a_folder_in_memory_has_a_size},
            {"every_limit_must_be_named", t_every_limit_must_be_named},
            {"a_name_is_letters_digits_and_lines", t_a_name_is_letters_digits_and_lines},
            {"the_largest_box_fits", t_the_largest_box_fits},
            {"one_too_many_is_refused", t_one_too_many_is_refused},
            {"a_command_has_one_word_or_more", t_a_command_has_one_word_or_more},
            {"a_failed_descriptor_is_not_a_box_without_a_filter", t_a_failed_descriptor_is_not_a_box_without_a_filter})
