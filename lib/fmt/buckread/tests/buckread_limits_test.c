#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/buckread/tests/buckread_kit.h"

enum { ROWS = 5, FILL = 0xA5 };

typedef struct limits_rows {
    buckread_target targets[ROWS];
    buckread_argument arguments[ROWS];
    buckread_item items[ROWS];
    buckread_named names[ROWS];
} limits_rows;

typedef struct limits_rooms {
    uint32_t targets;
    uint32_t arguments;
    uint32_t items;
    uint32_t names;
} limits_rooms;

static limits_rows rows;
static char large[BUCKREAD_BYTES + 1];

static void expect_filled(ctest_t *test, const void *from, size_t size) {
    const unsigned char *bytes = from;
    size_t other = 0;
    for (size_t place = 0; place < size; place++) {
        other += bytes[place] != FILL ? 1u : 0u;
    }
    CHECK_EQ_U64(test, other, 0);
}

static buckread_answer read_in(ctest_t *test, const char *text, limits_rooms rooms) {
    char file[256];
    core_buf_t into;
    buckread_answer answer;
    const buckread_memory memory = {.targets = rows.targets, .arguments = rows.arguments, .items = rows.items, .names = rows.names,
                                    .target_room = rooms.targets, .argument_room = rooms.arguments, .item_room = rooms.items, .name_room = rooms.names};
    memset(&rows, FILL, sizeof rows);
    CHECK(test, core_buf_init(&into, file, sizeof file));
    core_buf_put_str(&into, core_str_from_cstr("load(\"@gate//rules:c.bzl\", \"c_test\")\n"));
    core_buf_put_str(&into, core_str_from_cstr(text));
    CHECK(test, !core_buf_overflow(&into));
    answer = buckread_read(core_buf_str(&into), core_str_from_cstr("lib/a"), &memory);
    expect_filled(test, &rows.targets[rooms.targets], (ROWS - rooms.targets) * sizeof rows.targets[0]);
    expect_filled(test, &rows.arguments[rooms.arguments], (ROWS - rooms.arguments) * sizeof rows.arguments[0]);
    expect_filled(test, &rows.items[rooms.items], (ROWS - rooms.items) * sizeof rows.items[0]);
    expect_filled(test, &rows.names[rooms.names], (ROWS - rooms.names) * sizeof rows.names[0]);
    return answer;
}

static void expect_full(ctest_t *test, buckread_answer answer, uint32_t line) {
    CHECK_EQ_U64(test, answer.code, BUCKREAD_FULL);
    CHECK_EQ_U64(test, answer.line, line);
    CHECK_EQ_U64(test, answer.word.len, 0);
    CHECK_EQ_U64(test, answer.targets + answer.arguments + answer.items, 0);
}

static void t_each_room_is_kept(ctest_t *test) {
    const char *text = "c_test(name = \"x\", srcs = [\"a\", \"b\"])\n";
    const char *names = "_A = []\n_B = []\n";
    const char *targets = "c_test(name = \"x\")\nc_test(name = \"y\")\n";
    buckread_answer answer = read_in(test, text, (limits_rooms){1, 2, 3, 0});
    CHECK_EQ_U64(test, answer.code, BUCKREAD_READ);
    CHECK_EQ_U64(test, answer.targets, 1);
    CHECK_EQ_U64(test, answer.arguments, 2);
    CHECK_EQ_U64(test, answer.items, 3);
    expect_full(test, read_in(test, text, (limits_rooms){1, 2, 2, 0}), 2);
    expect_full(test, read_in(test, text, (limits_rooms){1, 1, 3, 0}), 2);
    expect_full(test, read_in(test, text, (limits_rooms){0, 2, 3, 0}), 2);
    expect_full(test, read_in(test, targets, (limits_rooms){1, 4, 4, 0}), 3);
    CHECK_EQ_U64(test, read_in(test, targets, (limits_rooms){2, 2, 2, 0}).code, BUCKREAD_READ);
    expect_full(test, read_in(test, names, (limits_rooms){0, 0, 0, 1}), 3);
    CHECK_EQ_U64(test, read_in(test, names, (limits_rooms){0, 0, 0, 2}).code, BUCKREAD_READ);
    expect_full(test, read_in(test, "_A = [\"a\", \"b\"]\n_B = _A + _A\n", (limits_rooms){0, 0, 3, 2}), 3);
}

static core_str_t many_targets(uint32_t count) {
    core_buf_t into;
    (void)core_buf_init(&into, large, sizeof large);
    core_buf_put_str(&into, core_str_from_cstr("load(\"@gate//rules:c.bzl\", \"c_test\")\n"));
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(&into, core_str_from_cstr("c_test(name = \"t"));
        core_buf_put_u64(&into, index);
        core_buf_put_str(&into, core_str_from_cstr("\")\n"));
    }
    return core_buf_str(&into);
}

static void t_four_thousand_and_ninety_six_targets(ctest_t *test) {
    const buckread_memory *memory = buckread_kit_memory();
    const core_str_t package = core_str_from_cstr("lib/a");
    buckread_answer answer = buckread_kit_read(many_targets(BUCKREAD_TARGETS), package);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_READ);
    CHECK_EQ_U64(test, answer.targets, BUCKREAD_TARGETS);
    CHECK_EQ_U64(test, memory->targets[BUCKREAD_TARGETS - 1].line, 4097);
    CHECK(test, memory->target_room > BUCKREAD_TARGETS);
    expect_full(test, buckread_kit_read(many_targets(BUCKREAD_TARGETS + 1), package), 4098);
}

static void t_one_mebibyte(ctest_t *test) {
    const core_str_t package = core_str_from_cstr("lib/a");
    buckread_answer answer;
    memset(large, '#', sizeof large);
    CHECK_EQ_U64(test, buckread_kit_read((core_str_t){large, BUCKREAD_BYTES}, package).code, BUCKREAD_READ);
    answer = buckread_kit_read((core_str_t){large, BUCKREAD_BYTES + 1}, package);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_TOO_LARGE);
    CHECK_EQ_U64(test, answer.line, 0);
}

static void t_a_zero_byte_is_refused(ctest_t *test) {
    static const char behind[] = "load(\"@gate//rules:c.bzl\", \"c_test\")\nc_test(name = \"x\")\0";
    static const char inside[] = "load(\"@gate//rules:c.bzl\", \"c_test\")\nc_test(name = \"x\0y\")\n";
    static const char alone[] = "\n\0if";
    static const char comment[] = "# a\0b";
    const core_str_t package = core_str_from_cstr("lib/a");
    buckread_answer answer = buckread_kit_read((core_str_t){behind, sizeof behind - 1u}, package);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_NOT_OURS);
    CHECK_EQ_U64(test, answer.line, 2);
    CHECK_EQ_MEM(test, answer.word.ptr, answer.word.len, "\0", 1);
    answer = buckread_kit_read((core_str_t){inside, sizeof inside - 1u}, package);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_NOT_OURS);
    CHECK_EQ_MEM(test, answer.word.ptr, answer.word.len, "\"", 1);
    answer = buckread_kit_read((core_str_t){alone, sizeof alone - 1u}, package);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_NOT_OURS);
    CHECK_EQ_U64(test, answer.line, 2);
    answer = buckread_kit_read((core_str_t){comment, sizeof comment - 1u}, package);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_READ);
    CHECK_EQ_U64(test, answer.targets, 0);
}

CTEST_SUITE("buckread_limits", {"each_room_is_kept", t_each_room_is_kept},
            {"four_thousand_and_ninety_six_targets", t_four_thousand_and_ninety_six_targets}, {"one_mebibyte", t_one_mebibyte},
            {"a_zero_byte_is_refused", t_a_zero_byte_is_refused})
