#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/buckread/tests/buckread_kit.h"

static const char many_lines[] =
    "c_test(\n    name = \"x_test\",\n    srcs = [\"tests/x_test.c\"],\n    deps = [\":x\", \"//lib/b\", \"gate//ctest:perf\"],\n)\n";

static void t_a_target_over_many_lines(ctest_t *test) {
    const buckread_memory *memory = buckread_kit_memory();
    CHECK_EQ_STR(test, buckread_kit_show(many_lines),
                 "2 c_test x_test: name = \"x_test\"; srcs = [\"tests/x_test.c\"]; deps = [//lib/a:x //lib/b:b gate//ctest:perf]\n");
    CHECK_EQ_U64(test, memory->arguments[0].line, 3);
    CHECK_EQ_U64(test, memory->arguments[2].line, 5);
}

static void t_a_named_list_is_put_in(ctest_t *test) {
    CHECK_EQ_STR(test,
                 buckread_kit_show("_DEPS = [\":x\"]\nc_test(name = \"one\", srcs = [\"a.c\"] + [\"b.c\"], deps = _DEPS + [\"//lib/b:c\"] + _DEPS)\n"),
                 "3 c_test one: name = \"one\"; srcs = [\"a.c\" \"b.c\"]; deps = [//lib/a:x //lib/b:c //lib/a:x]\n");
    CHECK_EQ_STR(test, buckread_kit_show("_A = [\"a\"]\n_B = _A + _A\nc_library(name = \"x\", srcs = _B)\n"),
                 "4 c_library x: name = \"x\"; srcs = [\"a\" \"a\"]\n");
}

static void t_a_list_goes_on_inside_of_brackets(ctest_t *test) {
    CHECK_EQ_STR(test, buckread_kit_show("_A = [  # one\n    \"a#b\",  # \"no\"\n\n]\nc_test(name = \"x\", srcs = _A\n    + _A)\n"),
                 "6 c_test x: name = \"x\"; srcs = [\"a#b\" \"a#b\"]\n");
}

static void t_a_glob_is_handed_on(ctest_t *test) {
    const buckread_item *items = &buckread_kit_memory()->items[1];
    CHECK_EQ_STR(test,
                 buckread_kit_show("c_library(name = \"x\", srcs = glob([\"src/*.c\"]) + [\"y.c\"] + glob([\"o/*.c\"], exclude = [\"o/z.c\"]), "
                                   "headers = [])\n"),
                 "2 c_library x: name = \"x\"; srcs = [*\"src/*.c\" \"y.c\" *\"o/*.c\" -\"o/z.c\"]; headers = []\n");
    CHECK_EQ_U64(test, items[0].glob, 1);
    CHECK_EQ_U64(test, items[1].glob, 0);
    CHECK_EQ_U64(test, items[2].glob, 2);
    CHECK_EQ_U64(test, items[3].glob, 2);
    CHECK_EQ_STR(test, buckread_kit_show("c_test(name = \"x\", srcs = glob([\"a\",], exclude = [\"b\",],))\n"),
                 "2 c_test x: name = \"x\"; srcs = [*\"a\" -\"b\"]\n");
}

static void t_other_arguments_keep_their_name(ctest_t *test) {
    const buckread_argument *arguments = buckread_kit_memory()->arguments;
    CHECK_EQ_STR(test,
                 buckread_kit_show("c_library(name = \"x\", visibility = [\"PUBLIC\", \"//lib/b/...\"], max_bytes = 65536, nul = True, "
                                   "other = False, )  # end"),
                 "2 c_library x: name = \"x\"; visibility = [\"PUBLIC\" \"//lib/b/...\"]; max_bytes = 65536; nul = True; other = False\n");
    CHECK_EQ_U64(test, arguments[1].field, BUCKREAD_OTHER);
    CHECK(test, arguments[1].list);
    CHECK_EQ_U64(test, arguments[2].item_count, 1);
    CHECK(test, !arguments[2].list);
}

static void t_all_five_kinds_are_read(ctest_t *test) {
    CHECK_EQ_STR(test,
                 buckread_kit_whole("load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\")\nload(\"@gate//rules:c.bzl\", \"c_fuzz\", "
                                    "\"c_library\", \"c_test\")\nc_library(name = \"a\")\nc_test(name = \"b\")\nc_fuzz(name = \"c\")\n"
                                    "c_embed(name = \"d\")\nc_binary(name = \"e\")\n",
                                    ""),
                 "3 c_library a: name = \"a\"\n4 c_test b: name = \"b\"\n5 c_fuzz c: name = \"c\"\n6 c_embed d: name = \"d\"\n"
                 "7 c_binary e: name = \"e\"\n");
}

static void t_nothing_is_a_file_too(ctest_t *test) {
    const core_str_t nothing = {NULL, 0};
    buckread_answer answer = buckread_kit_read(nothing, nothing);
    CHECK_EQ_U64(test, answer.code, BUCKREAD_READ);
    CHECK_EQ_U64(test, answer.targets, 0);
    CHECK_EQ_STR(test, buckread_kit_show("# only a comment\n\n   \n"), "");
}

static void t_it_finds_an_argument(ctest_t *test) {
    const buckread_memory *memory = buckread_kit_memory();
    const buckread_argument *found;
    (void)buckread_kit_show(many_lines);
    found = buckread_find(memory, &memory->targets[0], BUCKREAD_DEPS);
    CHECK(test, found == &memory->arguments[2]);
    CHECK_EQ_U64(test, found == NULL ? 0u : found->item_count, 3);
    CHECK(test, buckread_find(memory, &memory->targets[0], BUCKREAD_HEADERS) == NULL);
    (void)buckread_kit_show("c_test(name = \"x\")\nc_test(name = \"y\", exported_deps = [], headers = [])\n");
    CHECK(test, buckread_find(memory, &memory->targets[0], BUCKREAD_HEADERS) == NULL);
    CHECK(test, buckread_find(memory, &memory->targets[1], BUCKREAD_HEADERS) == &memory->arguments[3]);
    CHECK(test, buckread_find(memory, &memory->targets[1], BUCKREAD_EXPORTED_DEPS) == &memory->arguments[2]);
}

CTEST_SUITE("buckread_rows", {"a_target_over_many_lines", t_a_target_over_many_lines}, {"a_named_list_is_put_in", t_a_named_list_is_put_in},
            {"a_list_goes_on_inside_of_brackets", t_a_list_goes_on_inside_of_brackets}, {"a_glob_is_handed_on", t_a_glob_is_handed_on},
            {"other_arguments_keep_their_name", t_other_arguments_keep_their_name}, {"all_five_kinds_are_read", t_all_five_kinds_are_read},
            {"nothing_is_a_file_too", t_nothing_is_a_file_too}, {"it_finds_an_argument", t_it_finds_an_argument})
