#include "apps/factory/loop/loopsys.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/loop/read/looptext.h"
#include "ctest/ctest.h"

extern char *mkdtemp(char *form);

enum {
    LOOPSYS_TEST_PATH = 256,
    LOOPSYS_TEST_LONG = 200000,
    LOOPSYS_TEST_RUN = 20,
    LOOPSYS_TEST_SECONDS = 9,
    LOOPSYS_TEST_TURNS = 400,
    LOOPSYS_TEST_TURN_MS = 10,
    LOOPSYS_TEST_ENDED_WITH = 20
};

static loopsys loopsys_test_system;
static loopsys loopsys_test_second;
static loopcommand loopsys_test_command;
static char loopsys_test_long[LOOPSYS_TEST_LONG];
static char loopsys_test_path[LOOPSYS_TEST_PATH];
static char loopsys_test_place[LOOPSYS_TEST_PATH];
static char loopsys_test_text[2 * LOOPSYS_TEST_PATH];

static bool loopsys_test_open(void) {
    static char path[] = "PATH=/usr/bin:/bin";
    static char *const environment[] = {path, NULL};
    const char *top = getenv("TMPDIR");
    (void)snprintf(loopsys_test_path, sizeof loopsys_test_path, "%s/loopsys.XXXXXX", top != NULL ? top : "/tmp");
    loopsys_init(&loopsys_test_system, environment);
    loopsys_init(&loopsys_test_second, environment);
    return mkdtemp(loopsys_test_path) != NULL && loopsys_open(&loopsys_test_system, loopsys_test_path)
           && loopsys_open(&loopsys_test_second, loopsys_test_path);
}

static bool loopsys_test_shell(const char *script, uint32_t seconds, core_str_t input, loopworld_answer *answer) {
    loopcommand_begin(&loopsys_test_command, core_str_from_cstr("sh"), seconds);
    loopcommand_add_words(&loopsys_test_command, "-c");
    loopcommand_add(&loopsys_test_command, core_str_from_cstr(script));
    loopsys_test_command.input = input;
    return loopcommand_run(&loopsys_test_system.world, &loopsys_test_command, answer);
}

static void a_command_gives_code_and_both_texts(ctest_t *test) {
    const core_str_t none = {NULL, 0};
    loopworld_answer answer;
    CHECK(test, loopsys_test_open());
    CHECK(test, loopsys_test_shell("echo out; echo err >&2; exit 7", 20, none, &answer));
    CHECK_EQ_I64(test, answer.code, 7);
    CHECK(test, looptext_is(answer.out, "out\n"));
    CHECK(test, looptext_is(answer.err, "err\n"));
}

static void a_long_input_comes_back_whole(ctest_t *test) {
    loopworld_answer answer;
    memset(loopsys_test_long, 'a', sizeof loopsys_test_long);
    CHECK(test, loopsys_test_open());
    CHECK(test, loopsys_test_shell("cat", 20, (core_str_t){loopsys_test_long, sizeof loopsys_test_long}, &answer));
    CHECK_EQ_I64(test, answer.code, 0);
    CHECK_EQ_U64(test, answer.out.len, sizeof loopsys_test_long);
    CHECK(test, memcmp(answer.out.ptr, loopsys_test_long, sizeof loopsys_test_long) == 0);
}

static void no_answer_in_time_or_no_program_is_said(ctest_t *test) {
    const core_str_t none = {NULL, 0};
    loopworld_answer answer;
    CHECK(test, loopsys_test_open());
    CHECK(test, !loopsys_test_shell("sleep 60", 1, none, &answer));
    CHECK(test, looptext_is(answer.err, "no answer in time"));
    loopcommand_begin(&loopsys_test_command, core_str_from_cstr("no-such-program-here"), 1);
    CHECK(test, !loopcommand_run(&loopsys_test_system.world, &loopsys_test_command, &answer));
    CHECK(test, looptext_is(answer.err, "it cannot be started"));
}

static void an_answer_that_is_too_long_is_said(ctest_t *test) {
    const core_str_t none = {NULL, 0};
    loopworld_answer answer;
    CHECK(test, loopsys_test_open());
    (void)snprintf(loopsys_test_text, sizeof loopsys_test_text, "head -c %d /dev/zero", LOOPSYS_OUT_BYTES + 1);
    CHECK(test, !loopsys_test_shell(loopsys_test_text, 9, none, &answer));
    CHECK(test, answer.cut);
    CHECK(test, looptext_is(answer.err, "its answer is too long"));
    CHECK(test, loopsys_test_shell("echo short", 9, none, &answer));
    CHECK(test, !answer.cut);
    CHECK(test, looptext_is(answer.out, "short\n"));
}

static loopworld_tree loopsys_test_look(const loopworld_output *output) {
    const loopworld *world = &loopsys_test_system.world;
    loopworld_tree tree = world->ops->look(world->context, output);
    for (uint32_t turn = 0; turn < LOOPSYS_TEST_TURNS && tree == LOOPWORLD_USED; turn++) {
        (void)world->ops->rest(world->context, LOOPSYS_TEST_TURN_MS);
        tree = world->ops->look(world->context, output);
    }
    return tree;
}

static void a_build_output_with_an_open_file_is_used(ctest_t *test) {
    enum { RUN = 20 };
    const loopworld *world = &loopsys_test_system.world;
    const core_str_t none = {NULL, 0};
    loopworld_output output = {.run = RUN};
    loopworld_answer answer;
    int32_t file;
    CHECK(test, loopsys_test_open());
    output.runs = core_str_from_cstr(loopsys_test_path);
    (void)snprintf(loopsys_test_text, sizeof loopsys_test_text, "cd %.200s && mkdir -p 20/buck-out && echo one > 20/buck-out/one", loopsys_test_path);
    CHECK(test, loopsys_test_shell(loopsys_test_text, 9, none, &answer));
    CHECK_EQ_I64(test, answer.code, 0);
    CHECK_EQ_I64(test, loopsys_test_look(&output), LOOPWORLD_PLAIN);
    (void)snprintf(loopsys_test_place, sizeof loopsys_test_place, "%.200s/20/buck-out/one", loopsys_test_path);
    file = open(loopsys_test_place, O_RDONLY);
    CHECK(test, file >= 0);
    CHECK_EQ_I64(test, world->ops->look(world->context, &output), LOOPWORLD_USED);
    CHECK_EQ_I64(test, close(file), 0);
    CHECK_EQ_I64(test, loopsys_test_look(&output), LOOPWORLD_PLAIN);
}

static bool loopsys_test_does(const char *words) {
    const core_str_t none = {NULL, 0};
    loopworld_answer answer;
    (void)snprintf(loopsys_test_text, sizeof loopsys_test_text, "cd %.200s && %.200s", loopsys_test_path, words);
    return loopsys_test_shell(loopsys_test_text, LOOPSYS_TEST_SECONDS, none, &answer) && answer.code == 0;
}

static bool loopsys_test_beside(const char *script) {
    int32_t file;
    bool good;
    if (!loopsys_test_open()) return false;
    (void)snprintf(loopsys_test_place, sizeof loopsys_test_place, "%.200s/own", loopsys_test_path);
    file = open(loopsys_test_place, O_WRONLY | O_CREAT | O_EXCL, 0700);
    good = file >= 0 && write(file, script, strlen(script)) == (ssize_t)strlen(script);
    if (file >= 0) (void)close(file);
    loopsys_test_system.own = loopsys_test_place;
    return good;
}

static loopworld_tree loopsys_test_hear(uint64_t *bytes) {
    const loopworld *world = &loopsys_test_system.world;
    const loopworld_output output = {.runs = core_str_from_cstr(loopsys_test_path), .run = LOOPSYS_TEST_RUN};
    return world->ops->clear(world->context, &output, bytes);
}

static loopworld_tree loopsys_test_end(uint64_t *bytes) {
    const loopworld *world = &loopsys_test_system.world;
    loopworld_tree tree = loopsys_test_hear(bytes);
    for (uint32_t turn = 0; turn < LOOPSYS_TEST_TURNS && tree == LOOPWORLD_GOES; turn++) {
        (void)world->ops->rest(world->context, LOOPSYS_TEST_TURN_MS);
        tree = loopsys_test_hear(bytes);
    }
    return tree;
}

static void a_clearing_goes_beside_and_is_heard(ctest_t *test) {
    uint64_t bytes = 1;
    CHECK(test, loopsys_test_beside("#!/bin/sh\n[ \"$2 $3\" = 'clears-for-the-loop 20' ] || exit 1\n"
                                    "until [ -e \"$1/go\" ]; do sleep 0.02; done\nprintf 77\nexit 24\n"));
    CHECK_EQ_I64(test, loopsys_test_hear(&bytes), LOOPWORLD_GOES);
    CHECK_EQ_I64(test, loopsys_test_hear(&bytes), LOOPWORLD_GOES);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, loopsys_test_does("touch go"));
    CHECK_EQ_I64(test, loopsys_test_end(&bytes), LOOPWORLD_TAKEN);
    CHECK_EQ_U64(test, bytes, 77);
}

static void a_clearing_that_was_left_ends_before_the_next(ctest_t *test) {
    const loopworld *world = &loopsys_test_system.world;
    loopworld_tree tree = LOOPWORLD_USED;
    uint64_t bytes;
    CHECK(test, loopsys_test_beside("#!/bin/sh\ntrap '' TERM\nmkdir \"$1/one\" || exit 24\nwhile :; do sleep 0.02; done\n"));
    CHECK_EQ_I64(test, loopsys_test_hear(&bytes), LOOPWORLD_GOES);
    for (uint32_t turn = 0; turn < LOOPSYS_TEST_TURNS && !loopsys_test_does("test -d one"); turn++) (void)world->ops->rest(world->context, 1);
    world->ops->leave(world->context);
    CHECK_EQ_I64(test, loopsys_test_hear(&bytes), LOOPWORLD_USED);
    for (uint32_t turn = 0; turn < LOOPSYS_TEST_TURNS && tree == LOOPWORLD_USED; turn++) {
        (void)world->ops->rest(world->context, LOOPSYS_TEST_TURN_MS);
        tree = loopsys_test_end(&bytes);
    }
    CHECK_EQ_I64(test, tree, LOOPWORLD_TAKEN);
    world->ops->leave(world->context);
}

static void a_clearing_that_ends_in_another_way_is_no_success(ctest_t *test) {
    uint64_t bytes;
    CHECK(test, loopsys_test_beside("#!/bin/sh\nkill -KILL $$\n"));
    CHECK_EQ_I64(test, loopsys_test_end(&bytes), LOOPWORLD_BROKEN);
    CHECK(test, loopsys_test_beside("#!/bin/sh\nkill -TERM $$\n"));
    CHECK_EQ_I64(test, loopsys_test_end(&bytes), LOOPWORLD_USED);
    CHECK(test, loopsys_test_beside("#!/bin/sh\nexit 0\n"));
    CHECK_EQ_I64(test, loopsys_test_end(&bytes), LOOPWORLD_BROKEN);
    loopsys_test_system.own = "/no/such/program";
    CHECK_EQ_I64(test, loopsys_test_end(&bytes), LOOPWORLD_BROKEN);
}

static int32_t loopsys_test_clear_here(char *const *words) {
    const loopworld *world = &loopsys_test_system.world;
    int32_t ended = loopsys_clear_here(&loopsys_test_system, words);
    for (uint32_t turn = 0; turn < LOOPSYS_TEST_TURNS && ended == LOOPSYS_TEST_ENDED_WITH + LOOPWORLD_USED; turn++) {
        (void)world->ops->rest(world->context, LOOPSYS_TEST_TURN_MS);
        ended = loopsys_clear_here(&loopsys_test_system, words);
    }
    return ended;
}

static bool loopsys_test_notes_priority(char *const *words) {
    const uint32_t known = LOOPSYS_PRIORITY_CPU | LOOPSYS_PRIORITY_DISK;
    loopsys_test_system.beside.priority_missed = UINT8_MAX;
    if (loopsys_test_clear_here(words) != LOOPSYS_TEST_ENDED_WITH + LOOPWORLD_TAKEN) return false;
    return (loopsys_test_system.beside.priority_missed & ~known) == 0;
}

static void the_program_beside_clears_one_run_and_no_other(ctest_t *test) {
    enum { WORDS = 4 };
    static char program[] = "factory-loop";
    static char clears[] = "clears-for-the-loop";
    static char run[] = "20";
    static char wrong[] = "20x";
    char *words[] = {program, loopsys_test_path, clears, run, NULL};
    CHECK(test, loopsys_test_open());
    CHECK(test, loopsys_is_beside(WORDS, words));
    CHECK(test, !loopsys_is_beside(WORDS - 1, words));
    CHECK(test, loopsys_test_does("mkdir -p 20/buck-out/a 20/kept 30/buck-out && echo one > 20/buck-out/a/one"));
    CHECK(test, loopsys_test_notes_priority(words));
    CHECK(test, loopsys_test_does("test ! -e 20/buck-out && test -d 20/kept && test -d 30/buck-out"));
    CHECK_EQ_I64(test, loopsys_test_clear_here(words), LOOPSYS_TEST_ENDED_WITH + LOOPWORLD_NOTHING);
    CHECK(test, loopsys_test_does("ln -s ../30/buck-out 20/buck-out"));
    CHECK_EQ_I64(test, loopsys_test_clear_here(words), LOOPSYS_TEST_ENDED_WITH + LOOPWORLD_REFUSED);
    words[WORDS - 1] = wrong;
    CHECK_EQ_I64(test, loopsys_test_clear_here(words), LOOPSYS_TEST_ENDED_WITH + LOOPWORLD_BROKEN);
    CHECK(test, loopsys_test_does("test -d 30/buck-out"));
}

static void only_the_settings_given_are_seen(ctest_t *test) {
    const core_str_t none = {NULL, 0};
    loopworld_answer answer;
    CHECK(test, loopsys_test_open());
    loopcommand_begin(&loopsys_test_command, core_str_from_cstr("sh"), 20);
    loopcommand_add_words(&loopsys_test_command, "-c");
    loopcommand_add(&loopsys_test_command, core_str_from_cstr("echo $ONE"));
    loopcommand_set(&loopsys_test_command, "ONE=", core_str_from_cstr("two words"));
    CHECK(test, loopcommand_run(&loopsys_test_system.world, &loopsys_test_command, &answer));
    CHECK(test, looptext_is(answer.out, "two words\n"));
    CHECK(test, loopsys_test_shell("echo $ONE", 20, none, &answer));
    CHECK(test, looptext_is(answer.out, "\n"));
}

static void one_folder_has_one_lock(ctest_t *test) {
    CHECK(test, loopsys_test_open());
    CHECK(test, loopsys_lock(&loopsys_test_system));
    CHECK(test, !loopsys_lock(&loopsys_test_second));
}

static void files_are_laid_read_and_moved(ctest_t *test) {
    const loopworld *world = &loopsys_test_system.world;
    core_buf_t into;
    loopworld_room room;
    CHECK(test, loopsys_test_open());
    (void)snprintf(loopsys_test_place, sizeof loopsys_test_place, "%.200s/below/again/file", loopsys_test_path);
    CHECK(test, world->ops->lay(world->context, core_str_from_cstr(loopsys_test_place), core_str_from_cstr("word")));
    (void)core_buf_init(&into, loopsys_test_text, sizeof loopsys_test_text);
    CHECK(test, world->ops->read(world->context, core_str_from_cstr(loopsys_test_place), &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "word");
    CHECK(test, world->ops->move(world->context, "below", "above"));
    CHECK(test, !world->ops->read(world->context, core_str_from_cstr(loopsys_test_place), &into));
    CHECK(test, world->ops->room(world->context, core_str_from_cstr(loopsys_test_path), &room));
    CHECK(test, room.memory_gb >= 0);
    CHECK(test, world->ops->now_ms(world->context) > 0);
}

static void a_link_is_replaced_and_not_followed(ctest_t *test) {
    const loopworld *world = &loopsys_test_system.world;
    const core_str_t none = {NULL, 0};
    loopworld_answer answer;
    CHECK(test, loopsys_test_open());
    (void)snprintf(loopsys_test_text, sizeof loopsys_test_text, "cd %.200s && echo old > far && ln -s far near", loopsys_test_path);
    CHECK(test, loopsys_test_shell(loopsys_test_text, 20, none, &answer));
    CHECK_EQ_I64(test, answer.code, 0);
    (void)snprintf(loopsys_test_place, sizeof loopsys_test_place, "%.200s/near", loopsys_test_path);
    CHECK(test, world->ops->lay(world->context, core_str_from_cstr(loopsys_test_place), core_str_from_cstr("new")));
    (void)snprintf(loopsys_test_text, sizeof loopsys_test_text, "cd %.200s && cat near far", loopsys_test_path);
    CHECK(test, loopsys_test_shell(loopsys_test_text, 20, none, &answer));
    CHECK(test, looptext_is(answer.out, "newold\n"));
}

static void a_signal_ends_the_rest_each_time(ctest_t *test) {
    const loopworld *world = &loopsys_test_system.world;
    CHECK(test, loopsys_test_open() && loopsys_catch_signals());
    CHECK(test, world->ops->rest(world->context, 1));
    CHECK_EQ_I64(test, raise(SIGTERM), 0);
    CHECK_EQ_I64(test, raise(SIGTERM), 0);
    CHECK_EQ_I64(test, raise(SIGINT), 0);
    CHECK(test, !world->ops->rest(world->context, 60000));
}

CTEST_SUITE("loopsys", {"a_command_gives_code_and_both_texts", a_command_gives_code_and_both_texts},
            {"a_long_input_comes_back_whole", a_long_input_comes_back_whole},
            {"no_answer_in_time_or_no_program_is_said", no_answer_in_time_or_no_program_is_said},
            {"an_answer_that_is_too_long_is_said", an_answer_that_is_too_long_is_said},
            {"a_build_output_with_an_open_file_is_used", a_build_output_with_an_open_file_is_used},
            {"a_clearing_goes_beside_and_is_heard", a_clearing_goes_beside_and_is_heard},
            {"a_clearing_that_was_left_ends_before_the_next", a_clearing_that_was_left_ends_before_the_next},
            {"a_clearing_that_ends_in_another_way_is_no_success", a_clearing_that_ends_in_another_way_is_no_success},
            {"the_program_beside_clears_one_run_and_no_other", the_program_beside_clears_one_run_and_no_other},
            {"only_the_settings_given_are_seen", only_the_settings_given_are_seen}, {"one_folder_has_one_lock", one_folder_has_one_lock},
            {"files_are_laid_read_and_moved", files_are_laid_read_and_moved},
            {"a_signal_ends_the_rest_each_time", a_signal_ends_the_rest_each_time},
            {"a_link_is_replaced_and_not_followed", a_link_is_replaced_and_not_followed})
