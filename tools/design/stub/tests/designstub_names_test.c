#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/stub/tests/designstub_kit.h"

static const char *const words_of_c[] = {
    "int",      "return",   "struct",    "switch",    "default",   "for",       "while",      "void",      "const",          "static",
    "union",    "enum",     "if",        "else",      "do",        "case",      "break",      "continue",  "goto",           "long",
    "short",    "signed",   "unsigned",  "double",    "float",     "char",      "auto",       "extern",    "register",       "volatile",
    "sizeof",   "typedef",  "inline",    "restrict",  "_Alignas",  "_Alignof",  "_Atomic",    "_Bool",     "_Complex",       "_Generic",
    "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local", "bool", "true", "false",
};

static void t_names_that_are_words_of_c_are_refused(ctest_t *test) {
    char longer[64];
    for (size_t index = 0; index < sizeof words_of_c / sizeof words_of_c[0]; index++) {
        CHECK(test, designstub_is_c_keyword(core_str_from_cstr(words_of_c[index])));
        CHECK(test, !designstub_name_valid(core_str_from_cstr(words_of_c[index]), DESIGNSTUB_MAX_IDENT, NULL));
        (void)snprintf(longer, sizeof longer, "door.%s.scan", words_of_c[index]);
        CHECK(test, !designstub_name_valid(core_str_from_cstr(longer), DESIGNSTUB_MAX_IDENT, NULL));
    }
    CHECK(test, !designstub_is_c_keyword(core_str_from_cstr("ticket")));
}

static void t_names_with_bad_signs_are_refused(ctest_t *test) {
    static const char *const bad_signs[] = {
        "",           "door-scan", "door scan",  "door/scan", "Door.scan", "door.Scan", "door$scan", "door@scan",
        ".door",      "door.",     "door..scan", "1door",     "door.1scan", "_door",    "door._scan", "none",
        "record",     "door:scan", "door;scan",  "door+scan", "door\\scan",
    };
    for (size_t index = 0; index < sizeof bad_signs / sizeof bad_signs[0]; index++) {
        CHECK(test, !designstub_name_valid(core_str_from_cstr(bad_signs[index]), DESIGNSTUB_MAX_IDENT, NULL));
    }
    CHECK(test, designstub_name_valid(core_str_from_cstr("door.entry_2.scan"), DESIGNSTUB_MAX_IDENT, NULL));
    CHECK(test, designstub_name_valid(core_str_from_cstr("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), 47u, NULL));
    CHECK(test, !designstub_name_valid(core_str_from_cstr("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), 47u, NULL));
}

static void t_a_field_that_is_a_word_of_c_names_its_line(ctest_t *test) {
    static const char *const words[] = {"return", "true", "false", "bool"};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        char draft[64];
        (void)snprintf(draft, sizeof draft, "event door.moved draft %s:u8\n", words[index]);
        designstub_kit_open();
        designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.scan", "one.refused");
        designstub_kit_add(draft);
        CHECK_EQ_I64(test, designstub_kit_build(), 1);
        CHECK(test, designstub_kit_refused("leaf00.design", 17u, "bad_name"));
    }
}

static void t_a_part_or_event_that_is_a_word_of_c_is_refused(ctest_t *test) {
    designstub_kit_open();
    designstub_kit_leaf("app.struct", "systems/app/one/book", "door.scan", "one.refused");
    CHECK_EQ_I64(test, designstub_kit_build(), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 3u, "bad_name"));
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door.default", "one.refused");
    CHECK_EQ_I64(test, designstub_kit_build(), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 8u, "bad_name"));
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", "systems/app/one/book", "door", "one.refused");
    CHECK_EQ_I64(test, designstub_kit_build(), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 8u, "bad_name"));
}

typedef struct two_parts {
    const char *first_name;
    const char *first_folder;
    const char *first_takes;
    const char *second_name;
    const char *second_folder;
    const char *second_takes;
} two_parts;

static int build_two(const two_parts *parts) {
    designstub_kit_open();
    designstub_kit_leaf(parts->first_name, parts->first_folder, parts->first_takes, "one.refused");
    designstub_kit_leaf(parts->second_name, parts->second_folder, parts->second_takes, "two.refused");
    return designstub_kit_build();
}

static void t_two_events_with_one_c_name_are_refused(ctest_t *test) {
    CHECK_EQ_I64(test, build_two(&(two_parts){"app.one.book", "systems/app/one/book", "door.a_b",
                                              "app.two.list", "systems/app/two/list", "door_a.b"}), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 8u, "name_collision"));
    CHECK(test, strstr(designstub_kit_state.error.message, "door_a_b") != NULL);
}

static void t_two_subsystems_with_one_c_name_are_refused(ctest_t *test) {
    CHECK_EQ_I64(test, build_two(&(two_parts){"aa_b.c.book", "systems/aa_b/c/book", "door.scan",
                                              "aa.b_c.list", "systems/aa/b_c/list", "door.scan"}), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 3u, "name_collision"));
    CHECK(test, strstr(designstub_kit_state.error.message, "aa_b_c_catalog") != NULL);
}

static void t_a_scope_that_is_the_kind_of_another_subsystem_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, build_two(&(two_parts){"aa.b.book", "systems/aa/b/book", "c.scope",
                                              "aa.b_c.list", "systems/aa/b_c/list", "door.scan"}), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 3u, "name_collision"));
    CHECK(test, strstr(designstub_kit_state.error.message, "AA_B_C_SCOPE") != NULL);
}

static void t_an_event_named_as_a_part_of_a_module_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, build_two(&(two_parts){"app.one.book", "systems/app/one/book", "list.state",
                                              "app.two.list", "systems/app/two/list", "door.scan"}), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 6u, "name_collision"));
    CHECK(test, strstr(designstub_kit_state.error.message, "list_state") != NULL);
}

static void t_names_of_the_runtime_are_refused(ctest_t *test) {
    static const char *const events[] = {"ev.field", "uint8.t", "ctest.run", "t.handlers"};
    for (size_t index = 0; index < sizeof events / sizeof events[0]; index++) {
        designstub_kit_open();
        designstub_kit_leaf("app.one.book", "systems/app/one/book", events[index], "one.refused");
        CHECK_EQ_I64(test, designstub_kit_build(), 1);
        CHECK(test, designstub_kit_refused("leaf00.design", 8u, "name_collision"));
    }
}

static void t_two_modules_with_one_last_word_are_refused(ctest_t *test) {
    CHECK_EQ_I64(test, build_two(&(two_parts){"app.one.book", "systems/shared/book", "door.scan",
                                              "app.two.book", "systems/shared/book", "door.scan"}), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 6u, "name_collision"));
    CHECK_EQ_I64(test, build_two(&(two_parts){"app.one.book", "systems/app/one/book", "door.scan",
                                              "app.two.book", "systems/app/two/book", "door.scan"}), 1);
    CHECK(test, designstub_kit_refused("leaf01.design", 6u, "name_collision"));
    CHECK_EQ_I64(test, build_two(&(two_parts){"app.one.book", "systems/app/one/book", "door.scan",
                                              "app.two.book", "systems/app/two/list", "door.scan"}), 0);
}

static int build_folder(const char *folder) {
    designstub_kit_open();
    designstub_kit_leaf("app.one.book", folder, "door.scan", "one.refused");
    return designstub_kit_build();
}

static void t_a_module_in_the_folder_of_a_catalog_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, build_folder("systems/app/one/catalog"), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 6u, "folder_twice"));
    CHECK_EQ_I64(test, build_folder("lib/mod/door/catalog"), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 6u, "folder_twice"));
}

static void t_a_folder_that_makes_no_c_name_is_refused(ctest_t *test) {
    static const char *const folders[] = {
        "1bad/book", "systems/2nd/book", "systems/a-b/book", "systems/Door/book", "systems/_door/book", "systems/door.list/book",
        "systems/door/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    };
    for (size_t index = 0; index < sizeof folders / sizeof folders[0]; index++) {
        CHECK_EQ_I64(test, build_folder(folders[index]), 1);
        CHECK(test, designstub_kit_refused("leaf00.design", 6u, "bad_path"));
    }
    CHECK_EQ_I64(test, build_folder("systems/door/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), 0);
}

static void t_a_subsystem_name_has_at_most_47_bytes(ctest_t *test) {
    char name[80];
    char folder[80];
    for (int length = 23; length <= 24; length++) {
        (void)snprintf(name, sizeof name, "aaaaaaaaaaaaaaaaaaaaaaa.%.*s", length, "bbbbbbbbbbbbbbbbbbbbbbbb");
        (void)snprintf(folder, sizeof folder, "systems/app/one/book");
        designstub_kit_open();
        designstub_kit_leaf(name, folder, "door.scan", "one.refused");
        CHECK_EQ_I64(test, designstub_kit_build(), length - 23);
    }
    CHECK(test, designstub_kit_refused("leaf00.design", 3u, "bad_name"));
}

CTEST_SUITE("designstub_names",
            {"names_that_are_words_of_c_are_refused", t_names_that_are_words_of_c_are_refused},
            {"names_with_bad_signs_are_refused", t_names_with_bad_signs_are_refused},
            {"a_field_that_is_a_word_of_c_names_its_line", t_a_field_that_is_a_word_of_c_names_its_line},
            {"a_part_or_event_that_is_a_word_of_c_is_refused", t_a_part_or_event_that_is_a_word_of_c_is_refused},
            {"two_events_with_one_c_name_are_refused", t_two_events_with_one_c_name_are_refused},
            {"two_subsystems_with_one_c_name_are_refused", t_two_subsystems_with_one_c_name_are_refused},
            {"a_scope_that_is_the_kind_of_another_subsystem_is_refused", t_a_scope_that_is_the_kind_of_another_subsystem_is_refused},
            {"an_event_named_as_a_part_of_a_module_is_refused", t_an_event_named_as_a_part_of_a_module_is_refused},
            {"names_of_the_runtime_are_refused", t_names_of_the_runtime_are_refused},
            {"two_modules_with_one_last_word_are_refused", t_two_modules_with_one_last_word_are_refused},
            {"a_module_in_the_folder_of_a_catalog_is_refused", t_a_module_in_the_folder_of_a_catalog_is_refused},
            {"a_folder_that_makes_no_c_name_is_refused", t_a_folder_that_makes_no_c_name_is_refused},
            {"a_subsystem_name_has_at_most_47_bytes", t_a_subsystem_name_has_at_most_47_bytes})
