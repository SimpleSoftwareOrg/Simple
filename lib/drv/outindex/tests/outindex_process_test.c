#include <fcntl.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_real.h"

enum { PROCESSES = 8, TRIES = 1000, TRIES_EACH = TRIES / PROCESSES, SHARED = 2, PATH_BYTES = 1024, TURNS_MOST = 3 * TRIES, ENOUGH_MS = 60000 };

typedef bool (*child_work)(void);

typedef struct shared_notes {
    atomic_bool inside[SHARED];
    _Atomic uint64_t visits[SHARED];
} shared_notes;

enum { NUMBER_BYTES = sizeof(uint32_t), NOTES_BYTES = sizeof(shared_notes) };

extern int32_t kill(pid_t process, int32_t number);

static outreal mine;
static outreal theirs;
static char path[PATH_BYTES];
static int32_t leaving[2];
static int32_t inside[2];
static int32_t asked[SHARED][2];
static shared_notes *notes;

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

static bool make_notes(void) {
    static const shared_notes empty;
    (void)snprintf(path, sizeof path, "%s/notes", outreal_folder());
    const int32_t file = open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (file < 0) return false;
    const bool written = write(file, &empty, sizeof empty) == NOTES_BYTES;
    notes = mmap(NULL, sizeof *notes, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    return close(file) == 0 && written && notes != MAP_FAILED;
}

static bool is_row_of(const outindex_slot *found, uint64_t visits) {
    const outindex_digest tree = outreal_digest(visits);
    return found->used_s == visits && (visits == 0u || memcmp(&found->tree, &tree, sizeof tree) == 0);
}

static bool open_when_free(void) {
    outindex_rc said = outreal_open(&theirs);
    while (said == OUTINDEX_BUSY) {
        outreal_close(&theirs);
        said = outreal_open(&theirs);
    }
    return said == OUTINDEX_OK;
}

static bool write_when_free(const outindex_slot *slot) {
    outindex_rc said = outindex_slot_write(&theirs.index, slot);
    while (said == OUTINDEX_BUSY) said = outindex_slot_write(&theirs.index, slot);
    return said == OUTINDEX_OK;
}

static bool wait_until_another_one_asked(uint32_t number) {
    char byte = 0;
    return write(inside[1], &number, sizeof number) == NUMBER_BYTES && read(asked[number][0], &byte, 1) == 1;
}

static bool use_slot(uint32_t number, const outindex_slot *found) {
    if (atomic_exchange(&notes->inside[number], true)) return false;
    const uint64_t visits = atomic_load(&notes->visits[number]);
    const outindex_slot next = {.project = 1, .tree = outreal_digest(visits + 1u), .used_s = visits + 1u};
    if (!is_row_of(found, visits)) return false;
    atomic_store(&notes->visits[number], visits + 1u);
    return write_when_free(&next) && wait_until_another_one_asked(number) && atomic_exchange(&notes->inside[number], false);
}

static bool say_that_one_left(void) {
    return write(leaving[1], "l", 1) == 1;
}

static bool wait_until_one_left(void) {
    char byte = 0;
    return read(leaving[0], &byte, 1) == 1;
}

static outindex_rc visit(uint32_t number) {
    outindex_slot found;
    const outindex_rc said = outindex_slot_take(&theirs.index, number, &found);
    if (said != OUTINDEX_OK) return said;
    const bool used = use_slot(number, &found);
    const bool left = outindex_slot_leave(&theirs.index) == OUTINDEX_OK;
    return say_that_one_left() && used && left ? OUTINDEX_OK : OUTINDEX_FAILED;
}

static bool is_expected(outindex_rc said) {
    return said == OUTINDEX_OK || said == OUTINDEX_BUSY || said == OUTINDEX_TAKEN;
}

static bool visit_slots(void) {
    uint32_t done = 0;
    uint32_t refused = 0;
    if (!open_when_free()) return false;
    for (uint32_t turn = 0; done < TRIES_EACH && turn < TURNS_MOST; turn++) {
        const outindex_rc said = visit(turn % SHARED);
        if (said == OUTINDEX_OK) done++;
        refused = said == OUTINDEX_TAKEN ? refused + 1u : 0u;
        if (!is_expected(said) || (refused == SHARED && !wait_until_one_left())) return false;
        refused %= SHARED;
    }
    return done == TRIES_EACH;
}

static bool any_ends_well(void) {
    int status = 0;
    return wait(&status) > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static bool all_start(void) {
    size_t started = 0;
    while (started < PROCESSES && start(visit_slots) > 0) started++;
    return started == PROCESSES;
}

static bool all_end_well(void) {
    size_t good = 0;
    for (size_t place = 0; place < PROCESSES; place++) good += any_ends_well() ? 1u : 0u;
    return good == PROCESSES;
}

static bool is_refused(uint32_t number) {
    outindex_slot found;
    outindex_rc said = outindex_slot_take(&mine.index, number, &found);
    while (said == OUTINDEX_BUSY) said = outindex_slot_take(&mine.index, number, &found);
    if (said == OUTINDEX_OK) (void)outindex_slot_leave(&mine.index);
    return said == OUTINDEX_TAKEN;
}

static uint64_t ask_for_each_slot_in_use(void) {
    uint64_t refused = 0;
    uint32_t number = 0;
    (void)close(inside[1]);
    while (read(inside[0], &number, sizeof number) == NUMBER_BYTES) {
        if (is_refused(number)) refused++;
        if (write(asked[number][1], "a", 1) != 1) return 0;
    }
    return refused;
}

static bool make_pipes(void) {
    bool good = pipe(leaving) == 0 && pipe(inside) == 0;
    for (uint32_t number = 0; number < SHARED; number++) good = good && pipe(asked[number]) == 0;
    return good;
}

static bool close_pipes(void) {
    bool good = close(leaving[0]) == 0 && close(leaving[1]) == 0 && close(inside[0]) == 0;
    for (uint32_t number = 0; number < SHARED; number++) good = close(asked[number][0]) == 0 && close(asked[number][1]) == 0 && good;
    return good;
}

static void t_two_processes_never_take_one_slot(ctest_t *test) {
    uint64_t visits = 0;
    CHECK(test, outreal_begin() && make_notes() && make_pipes());
    CHECK_EQ_I64(test, outreal_open(&mine), OUTINDEX_OK);
    CHECK(test, all_start());
    CHECK_EQ_U64(test, ask_for_each_slot_in_use(), TRIES);
    CHECK(test, all_end_well());
    for (uint32_t number = 0; number < SHARED; number++) visits += atomic_load(&notes->visits[number]);
    CHECK_EQ_U64(test, visits, TRIES);
    outreal_close(&mine);
    CHECK(test, close_pipes() && munmap(notes, sizeof *notes) == 0);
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
