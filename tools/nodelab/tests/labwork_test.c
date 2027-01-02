#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "tools/nodelab/labdigest.h"
#include "tools/nodelab/labjudge.h"
#include "tools/nodelab/labwork.h"

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);
extern int32_t kill(pid_t process, int32_t number);
extern pid_t wait4(pid_t process, int32_t *status, int32_t options, struct rusage *usage);

enum { KIT_TRIES = 800 };

static char noted[1024];
static labjudge judge;

static void enter(ctest_t *test) {
    CHECK_EQ_I64(test, chdir(getenv("TMPDIR")), 0);
}

static void read_whole(const char *path) {
    FILE *file = fopen(path, "rb");
    size_t len = file == NULL ? 0 : fread(noted, 1, sizeof noted - 1, file);
    noted[len] = '\0';
    if (file != NULL) (void)fclose(file);
}

static pid_t start(char **words, int32_t count, const char *key) {
    pid_t child = fork();
    if (child != 0) return child;
    if (freopen("output", "ab", stdout) == NULL) _exit(99);
    _exit(labwork_run(count, words, core_str_from_cstr(key), 2));
}

static int32_t code_of_used(ctest_t *test, pid_t child, struct rusage *used) {
    int32_t status = 0;
    CHECK_EQ_I64(test, wait4(child, &status, 0, used), child);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static int32_t code_of(ctest_t *test, pid_t child) {
    int32_t status = 0;
    CHECK_EQ_I64(test, waitpid(child, &status, 0), child);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static uint32_t count_of(const char *word) {
    uint32_t count = 0;
    for (const char *place = strstr(noted, word); place != NULL; place = strstr(place + 1, word)) count++;
    return count;
}

static void check_judged(ctest_t *test, const char *list, labverdict verdict) {
    judge.log = fmemopen(NULL, sizeof noted, "w+");
    CHECK(test, judge.log != NULL);
    CHECK_EQ_I64(test, labjudge_texts(&judge, core_str_from_cstr(noted), core_str_from_cstr(list)), verdict);
    CHECK_EQ_I64(test, fclose(judge.log), 0);
}

static void t_labwork_notes_its_start_first(ctest_t *test) {
    char *words[] = {"labwork", "12", "exclusive", "60000", "0", "witness"};
    char wish[64];
    pid_t child;
    enter(test);
    child = start(words, 6, "1-1-14");
    for (uint32_t index = 0; index < KIT_TRIES && strchr(noted, '\n') == NULL; index++) {
        (void)poll(NULL, 0, 10);
        read_whole("witness");
    }
    CHECK(test, kill(child, SIGKILL) == 0);
    CHECK_EQ_I64(test, code_of(test, child), -1);
    read_whole("witness");
    (void)snprintf(wish, sizeof wish, "start 1-1-14 12 node=2 pid=%d at=", child);
    CHECK(test, strncmp(noted, wish, strlen(wish)) == 0);
    CHECK_EQ_U64(test, count_of("\n"), 1);
    CHECK(test, unlink("witness") == 0 && unlink("alone-12") == 0 && mkdir("alone-12", 0700) == 0);
    CHECK_EQ_I64(test, code_of(test, start(words, 6, "1-1-14")), LABWORK_BROKEN);
    read_whole("witness");
    CHECK_EQ_U64(test, count_of("start 1-1-14 12 node=2"), 1);
    CHECK_EQ_U64(test, count_of("\n"), 1);
}

static void run_two(ctest_t *test, char *class_word) {
    char *words[] = {"labwork", "12", class_word, "1500", "0", "witness"};
    pid_t first = start(words, 6, "1-1-14");
    pid_t second = start(words, 6, "1-1-15");
    CHECK_EQ_I64(test, code_of(test, first), 0);
    CHECK_EQ_I64(test, code_of(test, second), 0);
    read_whole("witness");
    CHECK_EQ_U64(test, count_of("start 1-1-1"), 2);
    CHECK_EQ_U64(test, count_of("end 1-1-1"), 2);
}

static void t_two_exclusive_copies_are_noticed(ctest_t *test) {
    char *words[] = {"labwork", "12", "exclusive", "0", "0", "./witness"};
    enter(test);
    run_two(test, "exclusive");
    CHECK_EQ_U64(test, count_of("twice 1-1-1"), 1);
    CHECK_EQ_U64(test, count_of("12 node=2\n"), 1);
    CHECK_EQ_I64(test, code_of(test, start(words, 6, "1-1-16")), 0);
    CHECK_EQ_I64(test, code_of(test, start(words, 6, "1-1-17")), 0);
    read_whole("witness");
    CHECK_EQ_U64(test, count_of("start "), 4);
    CHECK_EQ_U64(test, count_of("twice "), 1);
    CHECK(test, access("alone-12", F_OK) == 0 && unlink("witness") == 0);
    run_two(test, "pure");
    CHECK_EQ_U64(test, count_of("twice "), 0);
}

static uint64_t number_after(const char *word) {
    const char *place = strstr(noted, word);
    place = place == NULL ? NULL : strstr(place, " at=");
    return place == NULL ? 0 : strtoull(place + 4, NULL, 10);
}

static void t_labwork_does_what_its_words_say(ctest_t *test) {
    char *words[] = {"labwork", "1", "pure", "300", "77", "witness", "memory", "200"};
    static char list[512] =
        "1 job_wanted pure 0000000000000000000000000000000000000000000000000000000000000000\n"
        "2 placed 1 node=2\n3 ended 1-1-2 1 exit 77 counts ";
    core_buf_t into;
    struct rusage used;
    enter(test);
    CHECK_EQ_I64(test, code_of_used(test, start(words, 8, "1-1-2"), &used), 77);
    CHECK(test, used.ru_maxrss >= 200 * 1024);
    read_whole("output");
    CHECK_EQ_STR(test, noted, "job 1 try 1-1-2\n");
    CHECK(test, core_buf_init(&into, list + strlen(list), 80) && labdigest_of(core_str_from_cstr(noted), &into));
    core_buf_put_char(&into, '\n');
    read_whole("witness");
    CHECK_EQ_U64(test, count_of("end 1-1-2 1 code=77 at="), 1);
    CHECK(test, number_after("start") > 0 && number_after("end") >= number_after("start") + 300);
    check_judged(test, list, LAB_GOOD);
    CHECK_EQ_I64(test, code_of(test, start(words, 6, "1-1-2")), 77);
    read_whole("witness");
    check_judged(test, list, LAB_BROKEN);
}

static void t_the_key_comes_from_the_keeper(ctest_t *test) {
    static const char *const verbs[] = {"start", "settle", "start"};
    static const char *const keys[] = {"1-1-14", "1-1-14", "1-14"};
    for (uint32_t index = 0; index < 3; index++) {
        core_str_t key = {"", 0};
        bool found = false;
        pid_t child = fork();
        if (child == 0) {
            (void)execl("/bin/sh", "sh", "-c", "kill -STOP $$", "keeper", verbs[index], "folder", keys[index], (char *)NULL);
            _exit(99);
        }
        for (uint32_t turn = 0; turn < 50 && !found; turn++) {
            found = labwork_key(child, &key);
            (void)poll(NULL, 0, 10);
        }
        CHECK(test, found == (index == 0) && (!found || core_str_eq(key, core_str_from_cstr("1-1-14"))));
        CHECK(test, kill(child, SIGKILL) == 0 && waitpid(child, NULL, 0) == child);
    }
}

static void t_odd_words_are_refused(ctest_t *test) {
    char *good[] = {"labwork", "12", "pure", "0", "0", "witness", "memory", "1"};
    static const struct {
        uint32_t place;
        const char *word;
    } odd[] = {{1, "x"}, {2, "alone"}, {3, "3600001"}, {4, "256"}, {6, "disk"}, {7, "1537"}};
    enter(test);
    for (size_t index = 0; index < sizeof odd / sizeof odd[0]; index++) {
        static char word[16];
        char *kept = good[odd[index].place];
        good[odd[index].place] = strcpy(word, odd[index].word);
        CHECK_EQ_I64(test, code_of(test, start(good, 8, "1-1-14")), LABWORK_REFUSED);
        good[odd[index].place] = kept;
    }
    CHECK_EQ_I64(test, code_of(test, start(good, 5, "1-1-14")), LABWORK_REFUSED);
    CHECK_EQ_I64(test, code_of(test, start(good, 7, "1-1-14")), LABWORK_REFUSED);
    CHECK_EQ_I64(test, access("witness", F_OK), -1);
    good[5] = "nowhere/witness";
    CHECK_EQ_I64(test, code_of(test, start(good, 8, "1-1-14")), LABWORK_BROKEN);
    CHECK_EQ_I64(test, labwork_main(8, good), LABWORK_REFUSED);
}

CTEST_SUITE("labwork",
            {"labwork_notes_its_start_first", t_labwork_notes_its_start_first},
            {"two_exclusive_copies_are_noticed", t_two_exclusive_copies_are_noticed},
            {"labwork_does_what_its_words_say", t_labwork_does_what_its_words_say},
            {"the_key_comes_from_the_keeper", t_the_key_comes_from_the_keeper},
            {"odd_words_are_refused", t_odd_words_are_refused})
