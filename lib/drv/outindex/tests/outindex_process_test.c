#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_real.h"

enum { PROCESSES = 8, TRIES = 1000, TRIES_EACH = TRIES / PROCESSES, SHARED = 2, PATH_BYTES = 1024, TURNS_MOST = 2000000, ENOUGH_MS = 60000 };

typedef bool (*child_work)(void);

extern int32_t kill(pid_t process, int32_t number);

static outreal mine;
static outreal theirs;
static char path[PATH_BYTES];

static pid_t start(child_work work) {
    const pid_t child = fork();
    if (child == 0) _exit(work() ? 0 : 1);
    return child;
}

static bool ends_well(pid_t child) {
    int status = 0;
    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool knows_five(const outindex *index) {
    const outindex_result wanted = outreal_result(5);
    outindex_result found;
    return outindex_find(index, &wanted.key, &found) && memcmp(&found.digest, &wanted.digest, sizeof found.digest) == 0;
}

static bool learn_five(void) {
    const outindex_result result = outreal_result(5);
    return outreal_open(&theirs) == OUTINDEX_OK && !knows_five(&theirs.index) && outindex_add(&theirs.index, &result, 1) == OUTINDEX_OK;
}

static bool find_five(void) {
    return outreal_open(&theirs) == OUTINDEX_OK && knows_five(&theirs.index);
}

static void t_a_second_process_finds_the_result(ctest_t *test) {
    CHECK(test, outreal_begin());
    CHECK_EQ_I64(test, outreal_open(&mine), OUTINDEX_OK);
    CHECK(test, ends_well(start(learn_five)));
    CHECK(test, ends_well(start(find_five)));
    CHECK_EQ_I64(test, outindex_hold(&mine.index), OUTINDEX_OK);
    CHECK(test, knows_five(&mine.index));
    outreal_close(&mine);
    CHECK(test, outreal_end());
}

static bool path_of(const char *word, uint32_t number) {
    const int32_t bytes = snprintf(path, PATH_BYTES, "%s/%s-%u", outreal_folder(), word, number);
    return bytes > 0 && bytes < PATH_BYTES;
}

static uint64_t read_visits(uint32_t number) {
    uint64_t visits = 0;
    FILE *file = path_of("visits", number) ? fopen(path, "rb") : NULL;
    if (file == NULL) return 0;
    const size_t count = fread(&visits, sizeof visits, 1, file);
    return fclose(file) == 0 && count == 1u ? visits : UINT64_MAX;
}

static bool write_visits(uint32_t number, uint64_t visits) {
    FILE *file = path_of("visits", number) ? fopen(path, "wb") : NULL;
    if (file == NULL) return false;
    const size_t count = fwrite(&visits, sizeof visits, 1, file);
    return fclose(file) == 0 && count == 1u;
}

static bool go_inside(uint32_t number) {
    const int32_t inside = path_of("inside", number) ? open(path, O_CREAT | O_EXCL | O_WRONLY, 0600) : -1;
    return inside >= 0 && close(inside) == 0;
}

static bool go_outside(uint32_t number) {
    return path_of("inside", number) && unlink(path) == 0 && outindex_slot_leave(&theirs.index) == OUTINDEX_OK;
}

static bool is_row_of(const outindex_slot *found, uint64_t visits) {
    const outindex_digest tree = outreal_digest(visits);
    return found->used_s == visits && (visits == 0u || memcmp(&found->tree, &tree, sizeof tree) == 0);
}

static bool use_slot(uint32_t number, const outindex_slot *found) {
    if (!go_inside(number)) return false;
    const uint64_t visits = read_visits(number);
    const outindex_slot next = {.project = 1, .tree = outreal_digest(visits + 1u), .used_s = visits + 1u};
    if (!is_row_of(found, visits) || !write_visits(number, visits + 1u)) return false;
    return outindex_slot_write(&theirs.index, &next) == OUTINDEX_OK && go_outside(number);
}

static bool visit_slots(void) {
    uint32_t done = 0;
    if (outreal_open(&theirs) != OUTINDEX_OK) return false;
    for (uint32_t turn = 0; done < TRIES_EACH && turn < TURNS_MOST; turn++) {
        outindex_slot found;
        const uint32_t number = turn % SHARED;
        const outindex_rc said = outindex_slot_take(&theirs.index, number, &found);
        if (said == OUTINDEX_BUSY || said == OUTINDEX_TAKEN) continue;
        if (said != OUTINDEX_OK || !use_slot(number, &found)) return false;
        done++;
    }
    return done == TRIES_EACH;
}

static void t_two_processes_never_take_one_slot(ctest_t *test) {
    pid_t children[PROCESSES];
    uint64_t visits = 0;
    CHECK(test, outreal_begin());
    for (size_t place = 0; place < PROCESSES; place++) children[place] = start(visit_slots);
    for (size_t place = 0; place < PROCESSES; place++) CHECK(test, ends_well(children[place]));
    for (uint32_t number = 0; number < SHARED; number++) visits += read_visits(number);
    CHECK_EQ_U64(test, visits, TRIES);
    CHECK(test, outreal_end());
}

static pid_t start_and_wait_for_word(child_work work) {
    int32_t ready[2];
    char byte = 0;
    if (pipe(ready) != 0) return -1;
    const pid_t child = fork();
    if (child == 0) {
        if (work() && write(ready[1], "r", 1) == 1) (void)pause();
        _exit(1);
    }
    (void)close(ready[1]);
    const bool came = read(ready[0], &byte, 1) == 1;
    (void)close(ready[0]);
    return came ? child : -1;
}

static bool kill_child(pid_t child) {
    int status = 0;
    return child > 0 && kill(child, SIGKILL) == 0 && waitpid(child, &status, 0) == child && WIFSIGNALED(status);
}

static bool pin_five_and_take_a_slot(void) {
    const outindex_digest digest = outreal_digest(5);
    outindex_slot found;
    if (outreal_open(&theirs) != OUTINDEX_OK || outindex_slot_take(&theirs.index, 1, &found) != OUTINDEX_OK) return false;
    return outindex_pin(&theirs.index, &digest, 1) == OUTINDEX_OK;
}

static size_t pins_in_all_places(ctest_t *test) {
    outindex_pinned pinned;
    size_t count = 0;
    CHECK_EQ_I64(test, outindex_hold(&mine.index), OUTINDEX_OK);
    for (uint32_t place = 0; place < OUTINDEX_PLACES; place++) {
        CHECK_EQ_I64(test, outindex_pins(&mine.index, place, &pinned), OUTINDEX_OK);
        count += pinned.count;
    }
    outindex_release(&mine.index);
    return count;
}

static void t_the_pins_of_a_living_one_stay(ctest_t *test) {
    CHECK(test, outreal_begin());
    CHECK_EQ_I64(test, outreal_open(&mine), OUTINDEX_OK);
    const pid_t child = start_and_wait_for_word(pin_five_and_take_a_slot);
    CHECK_EQ_U64(test, pins_in_all_places(test), 1);
    CHECK_EQ_U64(test, pins_in_all_places(test), 1);
    CHECK(test, kill_child(child));
    outreal_close(&mine);
    CHECK(test, outreal_end());
}

static void t_the_pins_of_a_dead_process_are_gone(ctest_t *test) {
    outindex_slot found;
    CHECK(test, outreal_begin());
    CHECK_EQ_I64(test, outreal_open(&mine), OUTINDEX_OK);
    const pid_t child = start_and_wait_for_word(pin_five_and_take_a_slot);
    CHECK_EQ_I64(test, outindex_slot_take(&mine.index, 1, &found), OUTINDEX_TAKEN);
    (void)snprintf(path, sizeof path, "%s/pins-00", outreal_folder());
    CHECK(test, kill_child(child) && access(path, F_OK) == 0);
    CHECK_EQ_U64(test, pins_in_all_places(test), 0);
    CHECK(test, access(path, F_OK) != 0);
    CHECK_EQ_I64(test, outindex_slot_take(&mine.index, 1, &found), OUTINDEX_OK);
    outreal_close(&mine);
    CHECK(test, outreal_end());
}

static bool hold_for_ever(void) {
    return outreal_open(&theirs) == OUTINDEX_OK && outindex_hold(&theirs.index) == OUTINDEX_OK;
}

static uint64_t now_ms(void) {
    return pflock_sys_libc.now_ms(NULL);
}

static void t_a_lock_that_stays_taken_is_an_answer(ctest_t *test) {
    const outindex_result result = outreal_result(5);
    CHECK(test, outreal_begin());
    CHECK_EQ_I64(test, outreal_open(&mine), OUTINDEX_OK);
    const pid_t child = start_and_wait_for_word(hold_for_ever);
    const uint64_t before = now_ms();
    CHECK_EQ_I64(test, outindex_add(&mine.index, &result, 1), OUTINDEX_BUSY);
    CHECK(test, now_ms() - before >= OUTINDEX_WAIT_MS && now_ms() - before < ENOUGH_MS);
    CHECK(test, kill_child(child));
    CHECK_EQ_I64(test, outindex_add(&mine.index, &result, 1), OUTINDEX_OK);
    outreal_close(&mine);
    CHECK(test, outreal_end());
}

CTEST_SUITE("outindex_process", {"a_second_process_finds_the_result", t_a_second_process_finds_the_result},
            {"two_processes_never_take_one_slot", t_two_processes_never_take_one_slot},
            {"the_pins_of_a_living_one_stay", t_the_pins_of_a_living_one_stay},
            {"the_pins_of_a_dead_process_are_gone", t_the_pins_of_a_dead_process_are_gone},
            {"a_lock_that_stays_taken_is_an_answer", t_a_lock_that_stays_taken_is_an_answer})
