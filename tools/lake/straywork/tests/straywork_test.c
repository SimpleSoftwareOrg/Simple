#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/straywork/straywork.h"
#include "tools/lake/straywork/tests/straykit.h"

enum { TEST_WORDS = 5, TEST_WORD_BYTES = 32, TEST_SEEN = 3, TEST_SECOND_MS = 1000, TEST_TEXT_MAX = 4096, TEST_NEVER = 1000000 };

typedef struct test_span {
    int64_t first;
    int64_t last;
} test_span;

typedef struct test_seen {
    int64_t second;
    char text[STRAYDAY_LINE_MAX];
} test_seen;

typedef struct test_world {
    int64_t now_ms;
    int64_t stop_ms;
    int64_t first_ticks;
    test_span stray;
    test_span gap;
    test_span hidden;
    test_span full;
    test_span mute;
    test_seen seen[TEST_SEEN];
    const char *seen_file;
    uint32_t crowd;
    bool planted;
    bool list_fails;
    char output[TEST_TEXT_MAX];
    char complaint[128];
} test_world;

static const int64_t test_start = INT64_C(1767225600000);
static const char test_strays[] = "stray-20260101.csv";
static const char test_day[] = "strayday-20260101.csv";
static const char test_next_day[] = "strayday-20260102.csv";
static const char test_one_stray[] = "stray,1767225603000,1767225607000,cc1,/user/shell,440,5000\n";
static const char test_one_day[] = "day,20260101,1767225619000,18000,1,440,72000,6,not watched\n";
static test_world world;
static straywork test_work;
static char test_words[TEST_WORDS][TEST_WORD_BYTES];

static bool straywork_test_within(const test_span *span, int64_t second) {
    return second >= span->first && second <= span->last;
}

static void straywork_test_look_at_files(int64_t second) {
    for (uint32_t index = 0; index < TEST_SEEN; index++) {
        if (world.seen[index].second == second) {
            (void)snprintf(world.seen[index].text, sizeof world.seen[index].text, "%s", straykit_text(world.seen_file));
        }
    }
}

static void straywork_test_step(int64_t second) {
    straywork_test_look_at_files(second);
    straykit_full(straywork_test_within(&world.full, second));
    straykit_busy(100000u + 400u * (uint64_t)second);
    straykit_drop(300);
    if (straywork_test_within(&world.stray, second)) {
        straykit_process *stray = straykit_put(300, "cc1", "/user/shell");
        stray->ticks = (uint64_t)(world.first_ticks + 10 * (second - world.stray.first));
        stray->peak_kib = 5000;
    }
    for (uint32_t index = 0; index < world.crowd; index++) {
        straykit_put(1000u + index, "cc1", "/user/shell")->start = (uint64_t)second;
    }
    if (world.planted) {
        (void)straykit_put(301, "planted-word", "/user/shell");
    }
    if (straywork_test_within(&world.hidden, second)) {
        straykit_drop(1);
    } else {
        (void)straykit_put(1, "init", "/init.scope");
    }
}

static bool straywork_test_now(void *ctx, hwloop_now *now) {
    (void)ctx;
    *now = (hwloop_now){world.now_ms, test_start + world.now_ms, 0};
    return true;
}

static bool straywork_test_wait(void *ctx, int64_t steady_ms) {
    (void)ctx;
    world.now_ms = steady_ms;
    if (straywork_test_within(&world.gap, steady_ms / TEST_SECOND_MS)) {
        world.now_ms = (world.gap.last + 1) * TEST_SECOND_MS;
    }
    straywork_test_step(world.now_ms / TEST_SECOND_MS);
    return true;
}

static bool straywork_test_write(void *ctx, core_str_t text) {
    size_t used = strlen(world.output);
    (void)ctx;
    if (straywork_test_within(&world.mute, world.now_ms / TEST_SECOND_MS) || text.len >= sizeof world.output - used) {
        return false;
    }
    memcpy(world.output + used, text.ptr, text.len);
    world.output[used + text.len] = '\0';
    return true;
}

static bool straywork_test_complain(void *ctx, core_str_t text) {
    (void)ctx;
    (void)snprintf(world.complaint, sizeof world.complaint, "%s", text.ptr);
    return true;
}

static bool straywork_test_stopping(void *ctx) {
    (void)ctx;
    return world.now_ms >= world.stop_ms;
}

static const hwloop_ops test_ops = {straywork_test_now, straywork_test_wait, straywork_test_write, straywork_test_complain, straywork_test_stopping};

static bool straywork_test_list(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count) {
    return straykit_processes(ctx, into, capacity, count) && !world.list_fails;
}

static bool straywork_test_open(void *ctx, const char *path, ports_kfs_t *folder) {
    (void)ctx;
    *folder = straykit_again();
    return strcmp(path, "out") == 0;
}

static void straywork_test_begin(void) {
    static const test_span never = {TEST_NEVER, TEST_NEVER};
    memset(&world, 0, sizeof world);
    world.stray = never;
    world.gap = never;
    world.hidden = never;
    world.full = never;
    world.mute = never;
    world.seen_file = test_day;
    world.first_ticks = 4;
    straykit_clear();
    (void)straykit_folder();
}

static void straywork_test_one_stray(void) {
    straywork_test_begin();
    world.stray = (test_span){3, 7};
}

static int straywork_test_call(int count, const char *const *words) {
    char *arguments[TEST_WORDS];
    for (int index = 0; index < count; index++) {
        (void)snprintf(test_words[index], sizeof test_words[index], "%s", words[index]);
        arguments[index] = test_words[index];
    }
    memset(&test_work, 0, sizeof test_work);
    test_work.ops = &test_ops;
    test_work.open_folder = straywork_test_open;
    test_work.look.processes = straywork_test_list;
    test_work.look.reader.ops = &straykit_reading;
    return straywork_main(count, arguments, &test_work);
}

static int straywork_test_watch(int64_t start, int64_t stop) {
    static const char *const words[] = {"straywork", "cc1", "/work/box", "out"};
    world.now_ms = start * TEST_SECOND_MS - TEST_SECOND_MS / 2;
    world.stop_ms = stop * TEST_SECOND_MS;
    return straywork_test_call(4, words);
}

static int straywork_test_print(int64_t start, int64_t stop) {
    static const char *const words[] = {"straywork", "cc1", "/work/box"};
    world.now_ms = start * TEST_SECOND_MS - TEST_SECOND_MS / 2;
    world.stop_ms = stop * TEST_SECOND_MS;
    return straywork_test_call(3, words);
}

static const char *straywork_test_days(void) {
    static const char *const words[] = {"straywork", "days", "out"};
    world.output[0] = '\0';
    return straywork_test_call(3, words) == STRAYWORK_DONE ? world.output : "failed";
}

static void t_a_stray_gives_a_line_and_the_day_another(ctest_t *test) {
    straywork_test_one_stray();
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_DONE);
    CHECK_EQ_STR(test, straykit_text(test_strays), test_one_stray);
    CHECK_EQ_STR(test, straykit_text(test_day), test_one_day);
    CHECK_EQ_STR(test, world.output, "");
    straywork_test_one_stray();
    CHECK_EQ_I64(test, straywork_test_print(1, 20), STRAYWORK_DONE);
    CHECK_EQ_MEM(test, world.output, sizeof test_one_stray - 1u, test_one_stray, sizeof test_one_stray - 1u);
    CHECK_EQ_STR(test, world.output + sizeof test_one_stray - 1u, test_one_day);
    CHECK(test, !straykit_has(test_strays) && !straykit_has(test_day));
}

static void t_a_day_with_a_gap_is_not_a_clean_day(ctest_t *test) {
    static const struct {
        int64_t gap;
        int64_t watched_ms;
        const char *days;
    } rows[] = {{1, 86398000, "1\n"}, {10, 86398000, "1\n"}, {11, 86387000, "1\n"}, {3598, 82800000, "1\n"}, {3599, 82799000, "0\n"}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        strayday day = {0};
        straywork_test_begin();
        world.gap = (test_span){3601, 3599 + rows[index].gap};
        CHECK_EQ_I64(test, straywork_test_watch(1, 86405), STRAYWORK_DONE);
        CHECK(test, strayday_read(core_str_from_cstr(straykit_text(test_day)), &day));
        CHECK_EQ_I64(test, day.watched_ms, rows[index].watched_ms);
        CHECK_EQ_STR(test, straywork_test_days(), rows[index].days);
    }
}

static void straywork_test_over_midnight(void) {
    straywork_test_begin();
    world.stray = (test_span){86391, 86404};
    world.first_ticks = 100;
}

static void t_a_stray_over_midnight_counts_in_both_days(ctest_t *test) {
    straywork_test_over_midnight();
    CHECK_EQ_I64(test, straywork_test_watch(86391, 86410), STRAYWORK_DONE);
    CHECK_EQ_STR(test, straykit_text(test_day), "day,20260101,1767311999000,8000,1,800,32000,25,not watched\n");
    CHECK_EQ_STR(test, straykit_text(test_next_day), "day,20260102,1767312009000,9000,1,500,40000,12,not watched\n");
    CHECK(test, !straykit_has(test_strays));
    CHECK_EQ_STR(test, straykit_text("stray-20260102.csv"), "stray,1767311991000,1767312004000,cc1,/user/shell,2300,5000\n");
}

static void t_a_restart_goes_on(ctest_t *test) {
    straywork_test_begin();
    world.stray = (test_span){0, TEST_NEVER};
    world.first_ticks = 100;
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_DONE);
    CHECK_EQ_I64(test, straywork_test_watch(31, 50), STRAYWORK_DONE);
    CHECK_EQ_STR(test, straykit_text(test_day), "day,20260101,1767225649000,36000,2,3600,144000,25,not watched\n");
    CHECK_EQ_STR(test, straykit_text(test_strays),
                 "stray,1767225601000,1767225619000,cc1,/user/shell,2900,5000\nstray,1767225631000,1767225649000,cc1,/user/shell,5900,5000\n");
}

static void t_looks_that_fail_are_a_gap_only_when_long(ctest_t *test) {
    static const int64_t rows[][2] = {{7, 18000}, {13, 18000}, {14, 7000}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        strayday day = {0};
        straywork_test_begin();
        world.hidden = (test_span){5, rows[index][0]};
        CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_DONE);
        CHECK(test, strayday_read(core_str_from_cstr(straykit_text(test_day)), &day));
        CHECK_EQ_I64(test, day.watched_ms, rows[index][1]);
        CHECK_EQ_I64(test, (int64_t)day.all_ticks, rows[index][1] / TEST_SECOND_MS * 400);
    }
}

static void t_files_are_saved_once_a_minute(ctest_t *test) {
    straywork_test_begin();
    world.seen[0].second = 60;
    world.seen[1].second = 61;
    CHECK_EQ_I64(test, straywork_test_watch(1, 63), STRAYWORK_DONE);
    CHECK_EQ_STR(test, world.seen[0].text, "");
    CHECK_EQ_STR(test, world.seen[1].text, "day,20260101,1767225660000,59000,0,0,236000,0,not watched\n");
}

static void t_the_first_stray_is_saved_at_once(ctest_t *test) {
    static const char first[] = "day,20260101,1767225603000,2000,1,40,8000,5,not watched\n";
    straywork_test_one_stray();
    world.seen[0].second = 3;
    world.seen[1].second = 4;
    world.seen[2].second = 5;
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_DONE);
    CHECK_EQ_STR(test, world.seen[0].text, "");
    CHECK_EQ_STR(test, world.seen[1].text, first);
    CHECK_EQ_STR(test, world.seen[2].text, first);
    straywork_test_one_stray();
    world.full = (test_span){2, 5};
    world.seen[0].second = 6;
    world.seen[1].second = 7;
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_DONE);
    CHECK_EQ_STR(test, world.seen[0].text, "");
    CHECK_EQ_STR(test, world.seen[1].text, "day,20260101,1767225606000,5000,1,340,20000,17,not watched\n");
}

static void t_the_first_stray_of_a_new_day_is_saved_at_once(ctest_t *test) {
    straywork_test_over_midnight();
    world.seen_file = test_next_day;
    world.seen[0].second = 86401;
    CHECK_EQ_I64(test, straywork_test_watch(86391, 86410), STRAYWORK_DONE);
    CHECK_EQ_STR(test, world.seen[0].text, "day,20260102,1767312000000,0,1,100,4000,25,not watched\n");
}

static void t_a_killed_watcher_leaves_no_clean_day(ctest_t *test) {
    straywork_test_begin();
    world.stray = (test_span){70, 79};
    world.full = (test_span){100, 100};
    CHECK_EQ_I64(test, straywork_test_watch(1, 100), STRAYWORK_BROKEN);
    CHECK_EQ_I64(test, straywork_test_watch(105, 86405), STRAYWORK_DONE);
    CHECK_EQ_STR(test, straykit_text(test_day), "day,20260101,1767311999000,86363000,1,40,345452000,0,strays\n");
    CHECK(test, !straykit_has(test_strays));
    CHECK_EQ_STR(test, straywork_test_days(), "0\n");
}

static void t_a_day_is_left_only_when_it_is_saved(ctest_t *test) {
    straywork_test_begin();
    world.stray = (test_span){85500, 85509};
    world.full = (test_span){84600, 86419};
    world.seen[0].second = 86420;
    CHECK_EQ_I64(test, straywork_test_watch(1, 86440), STRAYWORK_DONE);
    CHECK(test, strstr(world.seen[0].text, ",clean\n") != NULL);
    CHECK_EQ_STR(test, straykit_text(test_day), "day,20260101,1767311999000,86398000,1,940,345592000,0,strays\n");
    CHECK_EQ_STR(test, straykit_text(test_strays), "stray,1767311100000,1767311109000,cc1,/user/shell,940,5000\n");
    CHECK_EQ_STR(test, straykit_text(test_next_day), "day,20260102,1767312039000,19000,0,0,76000,0,not watched\n");
}

static uint32_t straywork_test_files_with(const char *word, uint32_t *files) {
    static ports_kfs_dirent_t entry[8];
    static char name[PORTS_KFS_NAME_MAX + 1];
    ports_kfs_t folder = straykit_again();
    uint32_t found = 0;
    bool more = false;
    *files = 0;
    (void)folder.ops->list(folder.ctx, (core_str_t){NULL, 0}, (ports_kfs_page_t){entry, 8, files, &more});
    for (uint32_t index = 0; index < *files; index++) {
        memcpy(name, entry[index].name, entry[index].name_len);
        name[entry[index].name_len] = '\0';
        found += strstr(name, word) != NULL || strstr(straykit_text(name), word) != NULL ? 1u : 0u;
    }
    return found + (more ? 1u : 0u);
}

static void t_no_command_line_is_ever_written(ctest_t *test) {
    uint32_t files = 0;
    straywork_test_one_stray();
    world.planted = true;
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_DONE);
    CHECK_EQ_U64(test, straywork_test_files_with("planted-word", &files), 0);
    CHECK_EQ_U64(test, files, 2);
    CHECK_EQ_U64(test, straywork_test_files_with("cc1", &files), 1);
    CHECK_EQ_I64(test, straywork_test_print(1, 20), STRAYWORK_DONE);
    CHECK(test, strstr(world.output, "cc1") != NULL && strstr(world.output, "planted-word") == NULL);
    CHECK_EQ_STR(test, world.complaint, "");
    CHECK(test, !straykit_asked_for_more());
}

static void t_a_start_without_the_whole_proc_ends(ctest_t *test) {
    straywork_test_begin();
    world.hidden = (test_span){0, TEST_NEVER};
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_BROKEN);
    CHECK(test, strstr(world.complaint, "/proc") != NULL);
    straywork_test_begin();
    world.list_fails = true;
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_BROKEN);
    CHECK(test, strstr(world.complaint, "/proc") != NULL);
}

static void t_a_broken_file_of_the_day_ends_the_start(ctest_t *test) {
    straywork_test_begin();
    straykit_write(test_day, "day,x");
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_BROKEN);
    CHECK(test, strstr(world.complaint, "file of this day") != NULL);
    CHECK_EQ_STR(test, straykit_text(test_day), "day,x");
}

static void t_wrong_words_are_refused(ctest_t *test) {
    static const struct {
        int count;
        const char *words[TEST_WORDS];
    } rows[] = {
        {1, {"straywork"}},
        {2, {"straywork", "cc1"}},
        {2, {"straywork", "days"}},
        {5, {"straywork", "cc1", "/work/box", "out", "more"}},
        {4, {"straywork", "a/b", "/work/box", "out"}},
        {4, {"straywork", "cc1", "/", "out"}},
        {4, {"straywork", "cc1", "/work/box", "gone"}},
        {3, {"straywork", "days", "gone"}},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        uint32_t files = 0;
        straywork_test_begin();
        CHECK_EQ_I64(test, straywork_test_call(rows[index].count, rows[index].words), STRAYWORK_REFUSED);
        CHECK(test, world.complaint[0] != '\0' && world.output[0] == '\0');
        (void)straywork_test_files_with("", &files);
        CHECK_EQ_U64(test, files, 0);
    }
}

static void t_a_program_named_days_can_be_watched(ctest_t *test) {
    static const char *const words[] = {"straywork", "days", "/work/box", "out"};
    straywork_test_begin();
    CHECK_EQ_I64(test, straywork_test_call(4, words), STRAYWORK_DONE);
    CHECK_EQ_STR(test, world.output, "");
}

static void t_the_last_saving_is_asked(ctest_t *test) {
    straywork_test_one_stray();
    world.full = (test_span){5, TEST_NEVER};
    CHECK_EQ_I64(test, straywork_test_watch(1, 20), STRAYWORK_BROKEN);
    CHECK(test, strstr(world.complaint, "could not be written") != NULL);
}

static void t_a_crowd_of_strays_loses_no_line(ctest_t *test) {
    strayday day = {0};
    uint64_t lines = 0;
    straywork_test_begin();
    world.crowd = 400;
    CHECK_EQ_I64(test, straywork_test_watch(1, 31), STRAYWORK_DONE);
    for (const char *line = strchr(straykit_text(test_strays), '\n'); line != NULL; line = strchr(line + 1, '\n')) {
        lines++;
    }
    CHECK_EQ_U64(test, lines, 12000);
    CHECK(test, strayday_read(core_str_from_cstr(straykit_text(test_day)), &day));
    CHECK_EQ_U64(test, day.strays, 12000);
}

static void t_an_output_that_fails_ends_the_program(ctest_t *test) {
    static const int64_t starts[] = {1, 86391};
    static const int64_t fails[] = {4, 86400};
    for (size_t index = 0; index < sizeof starts / sizeof starts[0]; index++) {
        straywork_test_begin();
        world.stray = (test_span){starts[index], TEST_NEVER};
        world.mute = (test_span){fails[index], fails[index]};
        CHECK_EQ_I64(test, straywork_test_print(starts[index], fails[index] + 100), STRAYWORK_BROKEN);
        CHECK_EQ_I64(test, world.now_ms, fails[index] * TEST_SECOND_MS);
        CHECK_EQ_STR(test, world.complaint, "straywork: the output failed\n");
        CHECK_EQ_STR(test, world.output, "");
    }
}

static void t_a_gap_adds_no_processor_time(ctest_t *test) {
    straywork_test_begin();
    world.stray = (test_span){1, TEST_NEVER};
    world.gap = (test_span){11, 3610};
    CHECK_EQ_I64(test, straywork_test_watch(1, 3621), STRAYWORK_DONE);
    CHECK_EQ_STR(test, straykit_text(test_day), "day,20260101,1767229220000,18000,1,1800,72000,25,not watched\n");
}

static void t_a_broken_file_of_the_next_day_loses_no_stray(ctest_t *test) {
    static const char *const broken[] = {"day,x", "day,20260103,1767398400000,0,0,0,0,0,not watched\n"};
    for (size_t index = 0; index < sizeof broken / sizeof broken[0]; index++) {
        straywork_test_over_midnight();
        straykit_write(test_next_day, broken[index]);
        CHECK_EQ_I64(test, straywork_test_watch(86391, 86410), STRAYWORK_BROKEN);
        CHECK(test, strstr(world.complaint, "file of this day") != NULL);
        CHECK_EQ_STR(test, straykit_text(test_day), "day,20260101,1767311999000,8000,1,800,32000,25,not watched\n");
        CHECK_EQ_STR(test, straykit_text(test_strays), "stray,1767311991000,1767311999000,cc1,/user/shell,1800,5000\n");
        CHECK_EQ_STR(test, straykit_text(test_next_day), broken[index]);
        CHECK(test, !straykit_has("strayday-20260103.csv") && !straykit_has("stray-20260103.csv"));
    }
}

CTEST_SUITE("straywork",
            {"a_stray_gives_a_line_and_the_day_another", t_a_stray_gives_a_line_and_the_day_another},
            {"a_day_with_a_gap_is_not_a_clean_day", t_a_day_with_a_gap_is_not_a_clean_day},
            {"a_stray_over_midnight_counts_in_both_days", t_a_stray_over_midnight_counts_in_both_days},
            {"a_restart_goes_on", t_a_restart_goes_on},
            {"looks_that_fail_are_a_gap_only_when_long", t_looks_that_fail_are_a_gap_only_when_long},
            {"files_are_saved_once_a_minute", t_files_are_saved_once_a_minute},
            {"the_first_stray_is_saved_at_once", t_the_first_stray_is_saved_at_once},
            {"the_first_stray_of_a_new_day_is_saved_at_once", t_the_first_stray_of_a_new_day_is_saved_at_once},
            {"a_killed_watcher_leaves_no_clean_day", t_a_killed_watcher_leaves_no_clean_day},
            {"a_day_is_left_only_when_it_is_saved", t_a_day_is_left_only_when_it_is_saved},
            {"no_command_line_is_ever_written", t_no_command_line_is_ever_written},
            {"a_start_without_the_whole_proc_ends", t_a_start_without_the_whole_proc_ends},
            {"a_broken_file_of_the_day_ends_the_start", t_a_broken_file_of_the_day_ends_the_start},
            {"wrong_words_are_refused", t_wrong_words_are_refused},
            {"a_program_named_days_can_be_watched", t_a_program_named_days_can_be_watched},
            {"the_last_saving_is_asked", t_the_last_saving_is_asked},
            {"a_crowd_of_strays_loses_no_line", t_a_crowd_of_strays_loses_no_line},
            {"an_output_that_fails_ends_the_program", t_an_output_that_fails_ends_the_program},
            {"a_gap_adds_no_processor_time", t_a_gap_adds_no_processor_time},
            {"a_broken_file_of_the_next_day_loses_no_stray", t_a_broken_file_of_the_next_day_loses_no_stray})
