#include "apps/factory/loop/clean/loopclean.h"

#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "ctest/ctest.h"

enum { LOOPCLEAN_TEST_BOXES = 70, LOOPCLEAN_TEST_TEXT = 65536, LOOPCLEAN_TEST_ARENA = 1048576 };

typedef struct loopclean_scene {
    const char *mount;
    const char *answer;
    loopworld_tree tree;
    uint32_t boxes;
    uint32_t asked;
    uint32_t calls;
    uint32_t clears;
    uint32_t looks;
    uint32_t left;
    uint32_t goes;
    int32_t code;
    bool silent;
} loopclean_scene;

static loopclean loopclean_test_clean;
static loopclean_scene loopclean_test_scene;
static core_arena_t loopclean_test_arena;
static char loopclean_test_text[LOOPCLEAN_TEST_TEXT];
static _Alignas(64) unsigned char loopclean_test_memory[LOOPCLEAN_TEST_ARENA];

static void loopclean_test_boxes(const loopclean_scene *scene, uint32_t count, core_buf_t *into) {
    core_buf_put_char(into, '[');
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(into, ',');
        looptext_put(into, "{\"Mounts\":[{\"Source\":\"/\"},{\"Type\":\"tmpfs\"},{\"Source\":\"");
        looptext_put(into, scene->asked + index + 1u == scene->boxes ? scene->mount : "/other");
        looptext_put(into, "\"}]}");
    }
    core_buf_put_char(into, ']');
}

static bool loopclean_test_run(void *context, const loopcommand *command, loopworld_answer *answer) {
    loopclean_scene *scene = context;
    core_buf_t into;
    (void)core_buf_init(&into, loopclean_test_text, sizeof loopclean_test_text);
    scene->calls++;
    if (strcmp(command->word[1], "ps") == 0) {
        for (uint32_t index = 0; index < scene->boxes; index++) looptext_put(&into, "box\n");
    } else if (scene->answer != NULL) {
        looptext_put(&into, scene->answer);
    } else {
        loopclean_test_boxes(scene, command->words - 2u, &into);
        scene->asked += command->words - 2u;
    }
    answer->code = scene->code;
    answer->out = core_buf_str(&into);
    return !scene->silent;
}

static bool loopclean_test_real(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    core_buf_put_str(into, path);
    return true;
}

static loopworld_tree loopclean_test_look(void *context, const loopworld_output *output) {
    loopclean_scene *scene = context;
    (void)output;
    scene->looks++;
    return scene->tree;
}

static loopworld_tree loopclean_test_clear(void *context, const loopworld_output *output, uint64_t *bytes) {
    loopclean_scene *scene = context;
    (void)output;
    scene->clears++;
    if (scene->clears <= scene->goes) return LOOPWORLD_GOES;
    *bytes = 5;
    return LOOPWORLD_TAKEN;
}

static void loopclean_test_leave(void *context) {
    loopclean_scene *scene = context;
    scene->left++;
}

static loopclean_end loopclean_test_ask(int64_t run) {
    const loopclean_asked asked = {
        .runs = core_str_from_cstr("/top/runs"), .factory = core_str_from_cstr("/top"), .docker = core_str_from_cstr("docker"), .run = run};
    return loopclean_run(&loopclean_test_clean, &asked);
}

static loopclean_end loopclean_test_do(loopclean_scene scene) {
    static const loopworld_ops ops = {
        .run = loopclean_test_run, .real = loopclean_test_real, .look = loopclean_test_look, .clear = loopclean_test_clear, .leave = loopclean_test_leave};
    static loopworld world = {.ops = &ops, .context = &loopclean_test_scene};
    loopclean_test_scene = scene;
    loopclean_test_clean.clearing = 0;
    (void)core_arena_init(&loopclean_test_arena, loopclean_test_memory, sizeof loopclean_test_memory);
    loopclean_test_clean.world = &world;
    loopclean_test_clean.arena = &loopclean_test_arena;
    return loopclean_test_ask(20);
}

static bool loopclean_test_sees(const char *place) {
    return loopclean_sees(core_str_from_cstr(place), core_str_from_cstr("/top"), core_str_from_cstr("/top/runs/20/buck-out"));
}

static void a_mount_counts_when_it_shows_the_folder(ctest_t *test) {
    CHECK(test, loopclean_test_sees("/top/runs/20/buck-out"));
    CHECK(test, loopclean_test_sees("/top/runs/20"));
    CHECK(test, loopclean_test_sees("/top/runs"));
    CHECK(test, loopclean_test_sees("/top/runs/20/buck-out/below"));
}

static void another_mount_does_not_count(ctest_t *test) {
    CHECK(test, !loopclean_test_sees("/top/runs/2"));
    CHECK(test, !loopclean_test_sees("/top/runs/20/buck-out2"));
    CHECK(test, !loopclean_test_sees("/top/runs/200/buck-out"));
    CHECK(test, !loopclean_test_sees("/"));
    CHECK(test, !loopclean_test_sees("/top"));
    CHECK(test, !loopclean_test_sees("/other"));
}

static void a_free_folder_goes_once(ctest_t *test) {
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_PLAIN}), LOOPCLEAN_DONE);
    CHECK_EQ_U64(test, loopclean_test_scene.clears, 1);
    CHECK_EQ_U64(test, loopclean_test_clean.bytes, 5);
    CHECK_EQ_STR(test, loopclean_test_clean.words, "taken away");
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_PLAIN, .boxes = 1, .mount = "/top/runs/30"}), LOOPCLEAN_DONE);
}

static void a_clearing_at_work_is_only_heard(ctest_t *test) {
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_PLAIN, .goes = 2}), LOOPCLEAN_GOES);
    CHECK_EQ_I64(test, loopclean_test_clean.clearing, 20);
    CHECK_EQ_I64(test, loopclean_test_ask(20), LOOPCLEAN_GOES);
    CHECK_EQ_I64(test, loopclean_test_ask(20), LOOPCLEAN_DONE);
    CHECK_EQ_U64(test, loopclean_test_scene.looks, 1);
    CHECK_EQ_U64(test, loopclean_test_scene.calls, 1);
    CHECK_EQ_I64(test, loopclean_test_clean.clearing, 0);
}

static void a_clearing_that_was_left_begins_with_all_checks(ctest_t *test) {
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_PLAIN, .goes = 9}), LOOPCLEAN_GOES);
    loopclean_leave(&loopclean_test_clean);
    loopclean_leave(&loopclean_test_clean);
    CHECK_EQ_U64(test, loopclean_test_scene.left, 1);
    CHECK_EQ_I64(test, loopclean_test_ask(20), LOOPCLEAN_GOES);
    CHECK_EQ_U64(test, loopclean_test_scene.looks, 2);
    CHECK_EQ_U64(test, loopclean_test_scene.calls, 2);
}

static void a_mounted_folder_stays(ctest_t *test) {
    loopclean_scene scene = {.tree = LOOPWORLD_PLAIN, .boxes = 1, .mount = "/top/runs/20/buck-out/below"};
    CHECK_EQ_I64(test, loopclean_test_do(scene), LOOPCLEAN_LATER);
    CHECK_EQ_U64(test, loopclean_test_scene.clears, 0);
    scene.boxes = LOOPCLEAN_TEST_BOXES;
    CHECK_EQ_I64(test, loopclean_test_do(scene), LOOPCLEAN_LATER);
    CHECK_EQ_U64(test, loopclean_test_scene.asked, LOOPCLEAN_TEST_BOXES);
    CHECK_EQ_U64(test, loopclean_test_scene.clears, 0);
}

static void no_clear_answer_counts_as_in_use(ctest_t *test) {
    static const char *const answers[] = {"", "[", "{}", "[]", "[{}]", "[{\"Mounts\":{}}]", "[{\"Mounts\":[1]}]"};
    for (size_t index = 0; index < sizeof answers / sizeof answers[0]; index++) {
        const loopclean_scene scene = {.tree = LOOPWORLD_PLAIN, .boxes = 1, .answer = answers[index]};
        CHECK_EQ_I64(test, loopclean_test_do(scene), LOOPCLEAN_LATER);
        CHECK_EQ_U64(test, loopclean_test_scene.clears, 0);
    }
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_PLAIN, .silent = true}), LOOPCLEAN_LATER);
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_PLAIN, .code = 1}), LOOPCLEAN_LATER);
    CHECK_EQ_U64(test, loopclean_test_scene.clears, 0);
}

static void a_link_or_nothing_is_not_cleared(ctest_t *test) {
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_REFUSED}), LOOPCLEAN_DONE);
    CHECK_EQ_STR(test, loopclean_test_clean.words, "refused: a link or no plain folder");
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_NOTHING}), LOOPCLEAN_DONE);
    CHECK_EQ_STR(test, loopclean_test_clean.words, "nothing there");
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_USED}), LOOPCLEAN_LATER);
    CHECK_EQ_I64(test, loopclean_test_do((loopclean_scene){.tree = LOOPWORLD_BROKEN}), LOOPCLEAN_BROKEN);
    CHECK_EQ_U64(test, loopclean_test_scene.clears, 0);
}

CTEST_SUITE("loopclean", {"a_mount_counts_when_it_shows_the_folder", a_mount_counts_when_it_shows_the_folder},
            {"another_mount_does_not_count", another_mount_does_not_count},
            {"a_free_folder_goes_once", a_free_folder_goes_once}, {"a_clearing_at_work_is_only_heard", a_clearing_at_work_is_only_heard},
            {"a_clearing_that_was_left_begins_with_all_checks", a_clearing_that_was_left_begins_with_all_checks},
            {"a_mounted_folder_stays", a_mounted_folder_stays},
            {"no_clear_answer_counts_as_in_use", no_clear_answer_counts_as_in_use},
            {"a_link_or_nothing_is_not_cleared", a_link_or_nothing_is_not_cleared})
