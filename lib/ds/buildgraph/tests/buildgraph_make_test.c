#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/buildgraph/src/buildgraph_internal.h"
#include "lib/ds/buildgraph/tests/buildgraph_kit.h"

static buildgraph_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph g_next;
static buildgraph g_copy;
static buildgraph_work g_work;
static buildgraph_source g_source;
static buildgraph_answer g_answer;
static uint8_t g_zeros[BUILDGRAPH_SUM_BYTES + 1];
static char g_many_args[65536];
static buildgraph_entry g_many_entries[BUILDGRAPH_PACKAGES + 1];
static char g_many_paths[(BUILDGRAPH_PACKAGES + 1) * 16];

static buildgraph_answer make_base(ctest_t *test) {
    buildgraph_answer answer;
    buildgraph_kit_base(&g_tree);
    answer = buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work);
    CHECK_EQ_U64(test, answer.code, BUILDGRAPH_MADE);
    return answer;
}

static void t_the_form_does_not_change(ctest_t *test) {
    uint32_t target_a;
    uint32_t target_a1;
    (void)make_base(test);
    target_a = buildgraph_kit_target(&g_graph, "lib/a", "a");
    target_a1 = buildgraph_kit_target(&g_graph, "lib/a1", "a1");
    CHECK(test, buildgraph_kit_same_digest(&g_graph.targets[target_a].declared,
                                           "4c3385cd907ac5950ec1e8f646646336a0757dd610546bd2ae29e59516879d15"));
    CHECK(test, buildgraph_kit_same_digest(&g_graph.targets[target_a].digest,
                                           "cad8edc707f45ead66f37104cf883e2317d6d5f81c817623a29354f621815e78"));
    CHECK(test, buildgraph_kit_same_digest(&g_graph.targets[target_a1].digest,
                                           "64d3f5a1b2d1d85489b7f86a53d0c76b78b72a65654067c1c0f42f0dc6c26fa9"));
}

typedef struct step_expect {
    uint32_t read;
    const char *const *labels;
    uint32_t count;
} step_expect;

static void check_step(ctest_t *test, const char *path, const char *text, const step_expect *want) {
    buildgraph_answer answer;
    buildgraph_kit_set(&g_tree, path, text);
    answer = buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work);
    CHECK_EQ_U64(test, answer.code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, answer.read, want->read);
    CHECK(test, buildgraph_kit_same_changed(&g_graph, &g_next, want->labels, want->count));
    g_graph = g_next;
}

static void t_only_what_changed_is_read(ctest_t *test) {
    static const char *const all_but_words[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test",
                                                "//lib/a/deep:deep", "//lib/a1:a1", "//lib/a:a", "//lib/a:a_test"};
    static const char *const only_words[] = {"//lib/a/deep:words"};
    static const char *const only_at[] = {"//lib/a:a_test"};
    static const char *const only_a1[] = {"//lib/a1:a1"};
    CHECK_EQ_U64(test, make_base(test).read, 14u);
    check_step(test, "lib/a/BUCK",
               "# x\nload(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
               "c_library(name = \"a\", srcs = [\"src/a.c\"], headers = [\"a.h\"])\n"
               "c_test(name = \"a_test\", srcs = [\"tests/a_test.c\"], deps = [\":a\"])\n",
               &(step_expect){1u, NULL, 0u});
    check_step(test, "lib/a/a.h", "int a(int);\n", &(step_expect){1u, all_but_words, 7u});
    check_step(test, "lib/a/README.md", "x", &(step_expect){0u, NULL, 0u});
    check_step(test, "lib/a/deep/words.txt", "elf", &(step_expect){0u, only_words, 1u});
    check_step(test, "lib/a/tests/a_test.c", "\n", &(step_expect){1u, only_at, 1u});
    check_step(test, "lib/a/hidden.h", "\n", &(step_expect){1u, NULL, 0u});
    check_step(test, "lib/a1/main.c", "#include \"lib/a/hidden.h\"\n", &(step_expect){1u, only_a1, 1u});
    check_step(test, "lib/a/hidden.h", "int x;\n", &(step_expect){1u, only_a1, 1u});
}

static void t_a_new_file_joins_its_glob(ctest_t *test) {
    static const char *const owns[] = {"lib/a-b/src/b.c", "lib/a-b/src/more.c", "lib/a-b/src/new.c", "lib/a-b/b.h"};
    static const char *const changed[] = {"//lib/a-b:b", "//lib/a-b:b_fuzz", "//lib/a-b:b_test",
                                          "//lib/a/deep:deep", "//lib/a1:a1"};
    (void)make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a-b/src/new.c", "\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK(test, buildgraph_kit_owns_only(&g_next, buildgraph_kit_target(&g_next, "lib/a-b", "b"), owns, 4u));
    CHECK(test, buildgraph_kit_same_changed(&g_graph, &g_next, changed, 5u));
}

static void t_a_glob_twice_counts_once(ctest_t *test) {
    static const char *const owns[] = {"lib/a-b/src/b.c", "lib/a-b/src/more.c", "lib/a-b/b.h"};
    (void)make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a-b/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"b\", srcs = glob([\"src/*.c\"]) + glob([\"src/*.c\"]), headers = [\"b.h\"], exported_deps = [\"//lib/a\"])\n"
                       "c_test(name = \"b_test\", srcs = [\"tests/b_test.c\"], deps = [\":b\"])\n"
                       "c_fuzz(name = \"b_fuzz\", srcs = [\"tests/b_fuzz.c\"], deps = [\":b\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK(test, buildgraph_kit_owns_only(&g_next, buildgraph_kit_target(&g_next, "lib/a-b", "b"), owns, 3u));
    buildgraph_kit_set(&g_tree, "lib/a-b/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "_A = glob([\"src/*.c\"])\n"
                       "c_library(name = \"b\", srcs = _A + _A, headers = [\"b.h\"], exported_deps = [\"//lib/a\"])\n"
                       "c_test(name = \"b_test\", srcs = [\"tests/b_test.c\"], deps = [\":b\"])\n"
                       "c_fuzz(name = \"b_fuzz\", srcs = [\"tests/b_fuzz.c\"], deps = [\":b\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK(test, buildgraph_kit_owns_only(&g_next, buildgraph_kit_target(&g_next, "lib/a-b", "b"), owns, 3u));
}

typedef struct bad_field {
    size_t offset;
    uint32_t value;
} bad_field;

static void check_bad_field(ctest_t *test, uint32_t place) {
    static const bad_field fields[] = {
        {offsetof(buildgraph, form), 2u},
        {offsetof(buildgraph, package_count), BUILDGRAPH_PACKAGES + 1u},
        {offsetof(buildgraph, target_count), BUILDGRAPH_TARGETS + 1u},
        {offsetof(buildgraph, file_count), BUILDGRAPH_FILES + 1u},
        {offsetof(buildgraph, part_count), BUILDGRAPH_PARTS + 1u},
        {offsetof(buildgraph, use_count), BUILDGRAPH_USES + 1u},
        {offsetof(buildgraph, user_count), BUILDGRAPH_USES + 1u},
        {offsetof(buildgraph, setting_count), BUILDGRAPH_SETTINGS + 1u},
        {offsetof(buildgraph, own_count), BUILDGRAPH_OWNS + 1u},
        {offsetof(buildgraph, include_count), BUILDGRAPH_INCLUDES + 1u},
        {offsetof(buildgraph, text_bytes), BUILDGRAPH_TEXT_BYTES + 1u},
        {offsetof(buildgraph, targets[0].package), BUILDGRAPH_PACKAGES + 1u},
    };
    uint8_t *raw = (uint8_t *)&g_copy;
    memcpy(&g_copy, &g_graph, sizeof g_graph);
    memcpy(raw + fields[place].offset, &fields[place].value, sizeof fields[place].value);
    CHECK(test, !buildgraph_sound(&g_copy));
}

static void t_a_table_goes_through_a_file(ctest_t *test) {
    uint32_t words;
    (void)make_base(test);
    memcpy(&g_copy, &g_graph, sizeof g_graph);
    CHECK(test, buildgraph_sound(&g_copy));
    CHECK_EQ_U64(test, buildgraph_kit_target(&g_copy, "lib/a", "a"), buildgraph_kit_target(&g_graph, "lib/a", "a"));
    for (uint32_t place = 0; place < 12u; place++) check_bad_field(test, place);
    memcpy(&g_copy, &g_graph, sizeof g_graph);
    words = buildgraph_kit_target(&g_copy, "lib/a/deep", "words");
    g_copy.targets[words].unsure = BUILDGRAPH_IN_CIRCLE;
    CHECK(test, buildgraph_sound(&g_copy));
    CHECK_EQ_U64(test, buildgraph_circle(&g_copy, NULL, 0u), 0u);
}

static uint32_t text_offset_of(const buildgraph *graph, const char *needle) {
    core_str_t key = core_str_from_cstr(needle);
    uint32_t place = 0;
    while (place < graph->text_bytes) {
        core_str_t value = buildgraph_text(graph, place);
        if (core_str_eq(value, key)) return place;
        place += (uint32_t)value.len + 2u;
    }
    return BUILDGRAPH_NONE;
}

static void t_the_order_of_arguments_is_not_seen(ctest_t *test) {
    buildgraph_answer answer;
    uint32_t only;
    uint32_t lib_zz;
    uint32_t system_libs;
    (void)make_base(test);
    buildgraph_kit_set(&g_tree, "lib/a-b/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"
                       "c_library(name = \"b\", deps = [\"//lib/zz:new\"], system_libs = [\"pthread\"], srcs = [\"only.c\"])\n");
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    buildgraph_kit_set(&g_tree, "README.md", "x");
    answer = buildgraph_kit_make(&g_next, &g_graph, &g_tree, &g_work);
    CHECK_EQ_U64(test, answer.code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, answer.read, 0u);
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_copy, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, memcmp(&g_next, &g_copy, sizeof g_next), 0u);
    only = text_offset_of(&g_next, "only.c");
    lib_zz = text_offset_of(&g_next, "lib/zz");
    system_libs = text_offset_of(&g_next, "system_libs");
    CHECK(test, only < lib_zz && lib_zz < system_libs);
}

static void t_a_sum_over_its_room(ctest_t *test) {
    buildgraph_digest digest;
    buildgraph_sum_start(&g_work.sum);
    buildgraph_sum_bytes(&g_work.sum, g_zeros, BUILDGRAPH_SUM_BYTES);
    CHECK(test, buildgraph_sum_end(&g_work.sum, &digest));
    CHECK(test, buildgraph_kit_same_digest(&digest, "de2f256064a0af797747c2b97505dc0b9f3df0de4f489eac731c23ae9ca9cc31"));
    buildgraph_sum_start(&g_work.sum);
    buildgraph_sum_bytes(&g_work.sum, g_zeros, BUILDGRAPH_SUM_BYTES + 1u);
    CHECK(test, buildgraph_sum_end(&g_work.sum, &digest));
    CHECK(test, buildgraph_kit_same_digest(&digest, "7bc7006bdb23ce3ef7524dc1ed538b1dd52b3070efed29dd26499817a8290195"));
}

static bool missing_read(void *context, core_str_t path, core_str_t *text) {
    (void)context;
    (void)path;
    (void)text;
    return false;
}

static void check_many_packages(ctest_t *test) {
    uint32_t total = BUILDGRAPH_PACKAGES + 1u;
    g_source = (buildgraph_source){g_many_entries, total, {0}, NULL, missing_read};
    for (uint32_t index = 0; index < total; index++) {
        char *path = g_many_paths + index * 16u;
        path[0] = 'p';
        path[1] = (char)('0' + (index / 1000u) % 10u);
        path[2] = (char)('0' + (index / 100u) % 10u);
        path[3] = (char)('0' + (index / 10u) % 10u);
        path[4] = (char)('0' + index % 10u);
        memcpy(path + 5, "/BUCK", 6u);
        g_many_entries[index].path = (core_str_t){path, 10u};
        memset(g_many_entries[index].content.bytes, 0, BUILDGRAPH_DIGEST_BYTES);
    }
    g_answer = buildgraph_make(&g_graph, NULL, &g_source, &g_work);
    CHECK_EQ_U64(test, g_answer.code, BUILDGRAPH_FULL);
    CHECK(test, core_str_eq(g_answer.path, core_str_from_cstr("p2048/BUCK")));
    CHECK_EQ_U64(test, g_graph.form, 0u);
}

static bool empty_read(void *context, core_str_t path, core_str_t *text) {
    (void)context;
    (void)path;
    *text = (core_str_t){"", 0u};
    return true;
}

static void check_order_refusals(ctest_t *test) {
    static const buildgraph_entry gate_entry[] = {{{"gate/x.c", 8u}, {0}}};
    static const buildgraph_entry unsorted[] = {{{"b.c", 3u}, {0}}, {{"a.c", 3u}, {0}}};
    static const buildgraph_entry twice[] = {{{"a.c", 3u}, {0}}, {{"a.c", 3u}, {0}}};
    g_source = (buildgraph_source){gate_entry, 1u, {0}, NULL, empty_read};
    CHECK_EQ_U64(test, buildgraph_make(&g_graph, NULL, &g_source, &g_work).code, BUILDGRAPH_NOT_SORTED);
    CHECK_EQ_U64(test, g_graph.form, 0u);
    g_source.files = unsorted;
    g_source.file_count = 2u;
    CHECK_EQ_U64(test, buildgraph_make(&g_graph, NULL, &g_source, &g_work).code, BUILDGRAPH_NOT_SORTED);
    g_source.files = twice;
    CHECK_EQ_U64(test, buildgraph_make(&g_graph, NULL, &g_source, &g_work).code, BUILDGRAPH_NOT_SORTED);
    g_source.files = unsorted;
    g_source.file_count = 1u;
    g_source.read = missing_read;
    g_answer = buildgraph_make(&g_graph, NULL, &g_source, &g_work);
    CHECK_EQ_U64(test, g_answer.code, BUILDGRAPH_GONE);
    CHECK(test, core_str_eq(g_answer.path, core_str_from_cstr("b.c")));
}

static void check_buck_refusals(ctest_t *test) {
    static const buildgraph_entry buck_gone[] = {{{"lib/a/BUCK", 10u}, {0}}};
    g_source = (buildgraph_source){buck_gone, 1u, {0}, NULL, missing_read};
    g_answer = buildgraph_make(&g_graph, NULL, &g_source, &g_work);
    CHECK_EQ_U64(test, g_answer.code, BUILDGRAPH_GONE);
    CHECK(test, core_str_eq(g_answer.path, core_str_from_cstr("lib/a/BUCK")));
    CHECK_EQ_U64(test, g_graph.form, 0u);
    buildgraph_kit_clear(&g_tree);
    buildgraph_kit_set(&g_tree, "lib/a b/BUCK", "load(\"@gate//rules:c.bzl\", \"c_library\")\n");
    g_answer = buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work);
    CHECK_EQ_U64(test, g_answer.code, BUILDGRAPH_BAD_PACKAGE);
    CHECK(test, core_str_eq(g_answer.path, core_str_from_cstr("lib/a b/BUCK")));
    CHECK_EQ_U64(test, g_graph.form, 0u);
}

static void t_refusals(ctest_t *test) {
    check_order_refusals(test);
    check_buck_refusals(test);
    buildgraph_kit_base(&g_tree);
    buildgraph_kit_set(&g_tree, "lib/a/BUCK", "load(\"@gate//rules:c.bzl\", \"c_wasm\")\n");
    g_answer = buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work);
    CHECK_EQ_U64(test, g_answer.code, BUILDGRAPH_BAD_PACKAGE);
    CHECK(test, core_str_eq(g_answer.path, core_str_from_cstr("lib/a/BUCK")));
    CHECK(test, core_str_eq(g_answer.said.word, core_str_from_cstr("c_wasm")));
    CHECK_EQ_U64(test, g_graph.form, 0u);
    buildgraph_kit_set(&g_tree, "lib/a/BUCK",
                       "load(\"@gate//rules:c.bzl\", \"c_library\")\nc_library(name = \"a b\", srcs = [])\n");
    g_answer = buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work);
    CHECK_EQ_U64(test, g_answer.code, BUILDGRAPH_BAD_PACKAGE);
    CHECK(test, core_str_eq(g_answer.path, core_str_from_cstr("lib/a/BUCK")));
    CHECK_EQ_U64(test, g_graph.form, 0u);
    check_many_packages(test);
    buildgraph_kit_clear(&g_tree);
    CHECK_EQ_U64(test, buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    CHECK_EQ_U64(test, g_graph.target_count, 0u);
}

static size_t write_many_args(char *out) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, out, sizeof g_many_args);
    core_buf_put_str(&buffer, core_str_from_cstr("load(\"@gate//rules:c.bzl\", \"c_library\")\nc_library(name = \"x\""));
    for (uint32_t index = 0; index < BUILDGRAPH_ARGUMENTS; index++) {
        core_buf_put_str(&buffer, core_str_from_cstr(", k"));
        core_buf_put_u64(&buffer, index);
        core_buf_put_str(&buffer, core_str_from_cstr(" = 0"));
    }
    core_buf_put_str(&buffer, core_str_from_cstr(")\n"));
    return core_buf_overflow(&buffer) ? 0u : core_buf_len(&buffer);
}

static void t_a_file_with_too_many_arguments_is_no_empty_package(ctest_t *test) {
    size_t length = write_many_args(g_many_args);
    buildgraph_answer answer;
    CHECK(test, length > 0u);
    buildgraph_kit_clear(&g_tree);
    buildgraph_kit_set(&g_tree, "lib/a/BUCK", g_many_args);
    answer = buildgraph_kit_make(&g_graph, NULL, &g_tree, &g_work);
    CHECK_EQ_U64(test, answer.code, BUILDGRAPH_BAD_PACKAGE);
    CHECK(test, core_str_eq(answer.path, core_str_from_cstr("lib/a/BUCK")));
    CHECK_EQ_U64(test, answer.said.code, BUCKREAD_FULL);
    CHECK_EQ_U64(test, g_graph.form, 0u);
}

CTEST_SUITE("buildgraph_make",
            {"the_form_does_not_change", t_the_form_does_not_change},
            {"only_what_changed_is_read", t_only_what_changed_is_read},
            {"a_new_file_joins_its_glob", t_a_new_file_joins_its_glob},
            {"a_glob_twice_counts_once", t_a_glob_twice_counts_once},
            {"a_table_goes_through_a_file", t_a_table_goes_through_a_file},
            {"the_order_of_arguments_is_not_seen", t_the_order_of_arguments_is_not_seen},
            {"a_sum_over_its_room", t_a_sum_over_its_room},
            {"refusals", t_refusals},
            {"a_file_with_too_many_arguments_is_no_empty_package",
             t_a_file_with_too_many_arguments_is_no_empty_package})
