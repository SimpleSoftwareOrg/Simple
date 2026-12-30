#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/design/stub/tests/designstub_kit.h"

static void add_leaf(const char *subsystem, uint32_t number, const char *takes, const char *gives) {
    char name[64];
    char folder[128];
    char answer[64];
    (void)snprintf(answer, sizeof answer, "%s%u", gives, number);
    (void)snprintf(name, sizeof name, "app.%s.mod%u", subsystem, number);
    (void)snprintf(folder, sizeof folder, "systems/app/%s/mod%u", subsystem, number);
    designstub_kit_leaf(name, folder, takes, answer);
}

static void add_numbered(const char *form, uint32_t number) {
    core_str_t rest = core_str_from_cstr(form);
    core_str_t piece = {NULL, 0u};
    char text[64];
    char digits[16];
    bool more = true;
    (void)snprintf(digits, sizeof digits, "%u", number);
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("#"), &piece, &rest);
        (void)snprintf(text, sizeof text, "%.*s", (int)piece.len, piece.ptr);
        designstub_kit_add(text);
        if (more) designstub_kit_add(digits);
    }
}

static void add_events(uint32_t count, const char *form) {
    for (uint32_t index = 0; index < count; index++) add_numbered(form, index);
}

static int build_subsystems(uint32_t count) {
    static const char *const words[] = {"aa", "bb", "cc", "dd", "ee", "ff"};
    designstub_kit_open();
    for (uint32_t index = 0; index < count; index++) add_leaf(words[index], index, "door.scan", "door.out");
    return designstub_kit_build();
}

static void t_five_subsystems_fit_and_six_do_not(ctest_t *test) {
    CHECK_EQ_I64(test, build_subsystems(5u), 0);
    CHECK_EQ_U64(test, designstub_kit_state.subsys_count, 5u);
    CHECK_EQ_I64(test, build_subsystems(6u), 1);
    CHECK(test, designstub_kit_refused("leaf05.design", 3u, "too_many"));
}

static int build_libraries(uint32_t count) {
    designstub_kit_open();
    add_leaf("one", 0u, "one.scan", "one.out");
    add_events(count, "in lib#.scan from scanner\non lib#.scan gives one.out0\nevent lib#.scan draft ticket:u64\n");
    return designstub_kit_build();
}

static void t_sixteen_libraries_fit_and_seventeen_do_not(ctest_t *test) {
    CHECK_EQ_I64(test, build_libraries(16u), 0);
    CHECK_EQ_U64(test, designstub_kit_state.library_count, 16u);
    CHECK_EQ_I64(test, build_libraries(17u), 1);
    CHECK_EQ_STR(test, designstub_kit_state.error.rule, "too_many");
    CHECK_EQ_STR(test, designstub_kit_state.error.file, "leaf00.design");
}

static int build_events(uint32_t count) {
    static const char *const forms[] = {
        "in one.a# from scanner\non one.a# gives one.out0\nevent one.a# draft ticket:u64\n",
        "in one.b# from scanner\non one.b# gives one.out1\nevent one.b# draft ticket:u64\n",
        "in one.c# from scanner\non one.c# gives one.out2\nevent one.c# draft ticket:u64\n",
        "in one.d# from scanner\non one.d# gives one.out3\nevent one.d# draft ticket:u64\n",
        "in one.e# from scanner\non one.e# gives one.out4\nevent one.e# draft ticket:u64\n",
    };
    designstub_kit_open();
    for (uint32_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        add_leaf("one", index, "one.scan", "one.out");
        add_events(index < 4u ? 60u : count - 246u, forms[index]);
    }
    return designstub_kit_build();
}

static void t_256_events_fit_and_257_do_not(ctest_t *test) {
    CHECK_EQ_I64(test, build_events(256u), 0);
    CHECK_EQ_U64(test, designstub_kit_state.event_count, 256u);
    CHECK_EQ_U64(test, designstub_kit_state.subsystems[0].event_count, 256u);
    CHECK_EQ_I64(test, build_events(257u), 1);
    CHECK(test, designstub_kit_refused("leaf04.design", 49u, "too_many"));
}

static void add_wide_event(uint32_t number, uint32_t pairs) {
    char text[64];
    (void)snprintf(text, sizeof text, "event one.wide%u draft", number);
    designstub_kit_add(text);
    for (uint32_t index = 0; index < pairs; index++) {
        (void)snprintf(text, sizeof text, " fa%u:u8 fb%u:u16", index, index);
        designstub_kit_add(text);
    }
    designstub_kit_add("\n");
}

static int build_fields(uint32_t wide, uint32_t pairs) {
    designstub_kit_open();
    add_leaf("one", 0u, "one.scan", "one.out");
    for (uint32_t index = 0; index < wide; index++) add_wide_event(index, 16u);
    add_wide_event(wide, pairs);
    return designstub_kit_build();
}

static void t_an_event_of_32_fields_has_room_for_its_padding(ctest_t *test) {
    CHECK_EQ_I64(test, build_fields(0u, 16u), 0);
    CHECK_EQ_STR(test, designstub_kit_state.events[2].name, "one.wide0");
    CHECK_EQ_U64(test, designstub_kit_state.events[2].field_count, 48u);
    CHECK_EQ_I64(test, build_fields(0u, 17u), 2);
}

static void t_2048_fields_fit_and_more_do_not(ctest_t *test) {
    CHECK_EQ_I64(test, build_fields(42u, 10u), 0);
    CHECK_EQ_U64(test, designstub_kit_state.field_count, DESIGNSTUB_MAX_ALL_FIELDS);
    CHECK_EQ_I64(test, build_fields(42u, 11u), 1);
    CHECK(test, designstub_kit_refused("leaf00.design", 59u, "too_many"));
}

static int build_handlers(uint32_t count) {
    designstub_kit_open();
    add_leaf("one", 0u, "one.scan", "one.out");
    add_events(count - 1u, "in one.a# from scanner\non one.a# gives one.out0\nevent one.a# draft ticket:u64\n");
    return designstub_kit_build();
}

static void t_handlers_above_40_stand_in_a_second_file(ctest_t *test) {
    static const char more[] = "systems/app/one/mod0/src/mod0_on_more.c";
    CHECK_EQ_I64(test, build_handlers(40u), 0);
    CHECK(test, designstub_find_file(&designstub_kit_state, more) < 0);
    CHECK_EQ_I64(test, build_handlers(41u), 0);
    CHECK(test, designstub_kit_file_contains(more, "void mod0_on_one_scan("));
    CHECK(test, !designstub_kit_file_contains("systems/app/one/mod0/src/mod0_on.c", "void mod0_on_one_scan("));
    CHECK_EQ_I64(test, build_handlers(DESIGNSTUB_MAX_HANDLERS), 0);
    CHECK_EQ_U64(test, designstub_kit_state.modules[0].handler_count, DESIGNSTUB_MAX_HANDLERS);
    CHECK_EQ_I64(test, build_handlers(DESIGNSTUB_MAX_HANDLERS + 1u), 2);
}

static void open_64_modules(int width) {
    static const char *const words[] = {"aa", "bb", "cc", "dd", "ee"};
    static const char *const events[] = {"lib0.scan", "lib1.scan", "lib2.scan", "lib3.scan", "lib4.scan", "lib5.scan", "lib6.scan", "lib7.scan",
                                         "lib8.scan", "lib9.scan", "liba.scan", "libb.scan", "libc.scan", "libd.scan", "libe.scan", "libf.scan"};
    static char rule[4096];
    designstub_kit_open();
    for (uint32_t index = 0; index < DESIGNSTUB_MAX_MODULES; index++) {
        add_leaf(words[index % 5u], index, events[index % 16u], "lib0.out");
        for (uint32_t number = 0; width > 0 && number < 7u; number++) {
            (void)snprintf(rule, sizeof rule, "rule R%u %0*u\n", number + 2u, width, number);
            designstub_kit_add(rule);
        }
    }
}

static void t_64_modules_with_16_libraries_fit(ctest_t *test) {
    open_64_modules(0);
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    CHECK_EQ_U64(test, designstub_kit_state.module_count, 64u);
    CHECK_EQ_U64(test, designstub_kit_state.subsys_count, 5u);
    CHECK_EQ_U64(test, designstub_kit_state.library_count, 16u);
    CHECK_EQ_U64(test, designstub_kit_state.file_count, 64u * 7u + 21u * 4u + 2u);
    CHECK_EQ_U64(test, DESIGNSTUB_MAX_FILES, 64u * 8u + 21u * 4u + 2u);
}

static void t_a_text_above_the_store_is_refused(ctest_t *test) {
    open_64_modules(1500);
    CHECK_EQ_I64(test, designstub_kit_build(), 0);
    open_64_modules(2400);
    CHECK_EQ_I64(test, designstub_kit_build(), 2);
    CHECK_EQ_STR(test, designstub_kit_state.error.rule, "too_large");
}

CTEST_SUITE("designstub_limits",
            {"five_subsystems_fit_and_six_do_not", t_five_subsystems_fit_and_six_do_not},
            {"sixteen_libraries_fit_and_seventeen_do_not", t_sixteen_libraries_fit_and_seventeen_do_not},
            {"256_events_fit_and_257_do_not", t_256_events_fit_and_257_do_not},
            {"an_event_of_32_fields_has_room_for_its_padding", t_an_event_of_32_fields_has_room_for_its_padding},
            {"2048_fields_fit_and_more_do_not", t_2048_fields_fit_and_more_do_not},
            {"handlers_above_40_stand_in_a_second_file", t_handlers_above_40_stand_in_a_second_file},
            {"64_modules_with_16_libraries_fit", t_64_modules_with_16_libraries_fit},
            {"a_text_above_the_store_is_refused", t_a_text_above_the_store_is_refused})
