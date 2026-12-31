#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"
#include "lib/io/osal/osal.h"

extern int64_t syscall(int64_t number, ...);

enum { STEPS_MOST = 80, STACK_BYTES = 262144 };

static starterkit *const kit = &starterkit_bench;
static posix_fs_sys_t dying;
static uint32_t steps_left;

static void step(void) {
    if (steps_left == 0) (void)pproc_sys_libc.kill(NULL, getpid(), SIGKILL);
    steps_left--;
}

static int64_t dying_open(void *ctx, int folder, const char *name, posix_fs_open_kind_t kind) {
    if (kind != POSIX_FS_OPEN_READ) step();
    return posix_fs_sys_libc.openat(ctx, folder, name, kind);
}

static int64_t dying_write(void *ctx, int file, const void *bytes, size_t count) {
    step();
    return posix_fs_sys_libc.write(ctx, file, bytes, count);
}

static int64_t dying_rename(void *ctx, int folder, const char *from, const char *into) {
    int64_t said;
    step();
    said = posix_fs_sys_libc.renameat(ctx, folder, from, into);
    step();
    return said;
}

static void die_later(starter *self) {
    dying = posix_fs_sys_libc;
    dying.openat = dying_open;
    dying.write = dying_write;
    dying.renameat = dying_rename;
    self->folders[0].sys = &dying;
    self->folders[1].sys = &dying;
}

static bool wait_word(const char *word) {
    for (uint32_t turn = 0; turn < 4000; turn++) {
        if (starterkit_count(kit, "starts", word) > 0) return true;
        (void)poll(NULL, 0, 1);
    }
    return false;
}

static void t_the_program_goes_on_and_a_new_starter_finds_it(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_good(kit, "good"));
    CHECK(test, starterkit_dies(kit) > 0);
    CHECK(test, starterkit_alive(kit->noted.process));
    CHECK(test, starterkit_runs(kit));
    starterkit_turns(kit, 100);
    CHECK_EQ_U64(test, kit->machine.note.process, kit->noted.process);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    CHECK(test, starterkit_end_process(kit->noted.process) && starterkit_until_starts(kit, "good\nold\n"));
    starterkit_end(kit);
    CHECK(test, !starterkit_alive(kit->noted.process));
}

static bool pipe_put_aside(bool aside) {
    static char pipe_path[STARTER_PATH];
    static char kept[STARTER_PATH];
    (void)snprintf(pipe_path, sizeof pipe_path, "%s/pipe", kit->folder);
    (void)snprintf(kept, sizeof kept, "%s/pipe.kept", kit->folder);
    if (aside) return rename(pipe_path, kept) == 0 && mkdir(pipe_path, 0700) == 0;
    return rmdir(pipe_path) == 0 && rename(kept, pipe_path) == 0;
}

static bool runs_unheard(void) {
    if (!starterkit_begin(kit) || !starterkit_good(kit, "good") || starterkit_dies(kit) <= 0) return false;
    kit->noted.stage = STARTER_RUNS;
    kit->setup.times.ready_ms = 1;
    return starterkit_note_write(kit) && pipe_put_aside(true) && starterkit_open(kit);
}

static void t_a_program_that_cannot_be_heard_is_not_taken_as_late(ctest_t *test) {
    CHECK(test, runs_unheard());
    starterkit_turns(kit, 200);
    CHECK(test, starterkit_alive(kit->noted.process));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    CHECK(test, kit->machine.state == STARTER_WAITS && pipe_put_aside(false));
    kit->machine.setup.times.ready_ms = STARTERKIT_LONG_MS;
    CHECK(test, starterkit_until(kit, STARTER_LIVE, STARTER_RUNS));
    starterkit_end(kit);
}

static void t_a_new_starter_can_end_what_it_found(ctest_t *test) {
    CHECK(test, starterkit_begin(kit));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\ntrap '' TERM\necho ready >&3\nwhile :; do sleep 0.05; done\n"));
    CHECK(test, starterkit_dies(kit) > 0);
    kit->setup.times.end_ms = 200;
    CHECK(test, starterkit_runs(kit));
    starter_end_program(&kit->machine);
    CHECK(test, starterkit_until(kit, STARTER_DONE, STARTER_IDLE) && !starterkit_alive(kit->noted.process));
    starterkit_end(kit);
}

static void t_ready_said_without_a_starter_is_heard_by_the_next(ctest_t *test) {
    int32_t dead;
    CHECK(test, starterkit_begin(kit));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\necho here >>\"$1/starts\"\nwhile [ ! -e \"$1/go\" ]; do sleep 0.02; done\n"
                                     "echo ready >&3\necho said >>\"$1/starts\"\nexec sleep 60\n"));
    dead = starterkit_apart(kit, NULL);
    CHECK(test, wait_word("here") && starterkit_kill(dead) && starterkit_write(kit, "go", ""));
    CHECK(test, wait_word("said"));
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "here\nsaid\n");
    starterkit_end(kit);
}

static int32_t begin_stranger(void) {
    const int32_t stranger = fork();
    if (stranger != 0) return stranger;
    (void)setpgid(0, 0);
    (void)execl("/bin/sleep", "sleep", "60", (char *)NULL);
    _exit(1);
}

static bool stands_for(uint64_t stranger) {
    if (starterkit_dies(kit) == 0 || !starterkit_end_process(kit->noted.process)) return false;
    kit->noted.process = stranger;
    kit->noted.why = STARTER_WHY_PERSON;
    return starterkit_note_write(kit);
}

static void t_a_process_number_of_somebody_else_is_left_alone(ctest_t *test) {
    const int32_t child = begin_stranger();
    const uint64_t stranger = child > 0 ? (uint64_t)child : 0u;
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, stands_for(stranger) && starterkit_runs(kit));
    CHECK(test, kit->machine.note.process != stranger);
    CHECK(test, starterkit_alive(stranger));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    starterkit_end(kit);
    CHECK(test, starterkit_alive(stranger) && starterkit_kill(child));
}

_Alignas(64) static uint8_t stack[STACK_BYTES];

typedef struct lines {
    int32_t told[2];
    int32_t held[2];
} lines;

static void stay(void *context) {
    const lines *ends = context;
    const int64_t number = syscall(SYS_gettid);
    char byte = 0;
    if (write(ends->told[1], &number, sizeof number) == (ssize_t)sizeof number) (void)read(ends->held[0], &byte, 1);
}

static uint64_t begin_thread(ports_thread_t *thread, lines *ends) {
    const ports_osal_t *system = osal_port();
    int64_t number = 0;
    if (pipe(ends->told) != 0 || pipe(ends->held) != 0) return 0;
    if (system->ops->thread_start(system->ctx, thread, (ports_stack_t){stack, sizeof stack}, (ports_thread_run_t){stay, ends}) != PORTS_OS_OK) return 0;
    if (read(ends->told[0], &number, sizeof number) != (ssize_t)sizeof number || number == getpid()) return 0;
    return number > 1 ? (uint64_t)number : 0u;
}

static bool end_thread(ports_thread_t *thread, const lines *ends) {
    const ports_osal_t *system = osal_port();
    const bool joined = close(ends->held[1]) == 0 && system->ops->thread_join(system->ctx, thread) == PORTS_OS_OK;
    (void)close(ends->held[0]);
    (void)close(ends->told[0]);
    (void)close(ends->told[1]);
    return joined;
}

static void t_a_number_that_a_thread_has_now_does_not_stop_it(ctest_t *test) {
    ports_thread_t thread;
    lines ends;
    const uint64_t number = begin_thread(&thread, &ends);
    CHECK(test, number > 1 && starterkit_begin(kit) && starterkit_good(kit, "good"));
    CHECK(test, stands_for(number) && starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    starterkit_end(kit);
    CHECK(test, end_thread(&thread, &ends));
}

static bool folder_moves(void) {
    char before[STARTER_FOLDER];
    memcpy(before, kit->folder, sizeof before);
    (void)snprintf(kit->folder, sizeof kit->folder, "%.90s.new", before);
    return rename(before, kit->folder) == 0;
}

static bool moves_while_it_runs(void) {
    return starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_good(kit, "good") && starterkit_dies(kit) > 0 &&
           folder_moves();
}

static void t_a_run_file_of_another_folder_touches_no_program(ctest_t *test) {
    CHECK(test, moves_while_it_runs() && starterkit_open(kit));
    starterkit_turns(kit, 300);
    CHECK(test, kit->machine.state == STARTER_WAITS && !kit->machine.known);
    starter_end_program(&kit->machine);
    CHECK(test, kit->machine.state == STARTER_DONE && starterkit_alive(kit->noted.process));
    starter_close(&kit->machine);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    (void)starterkit_end_process(kit->noted.process);
    starterkit_end(kit);
}

static void t_a_moved_folder_goes_on_when_its_program_has_ended(ctest_t *test) {
    CHECK(test, moves_while_it_runs() && starterkit_end_process(kit->noted.process) && starterkit_runs(kit));
    starter_close(&kit->machine);
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    CHECK(test, kit->machine.note.backs == 0 && starterkit_count(kit, "app/journal", " back ") == 0);
    starterkit_end(kit);
}

static bool gets_a_run_file_of_another_folder(void) {
    if (!starterkit_begin(kit) || !starterkit_good(kit, "good") || starterkit_dies(kit) == 0) return false;
    kit->noted.key ^= 1u;
    kit->noted.why = STARTER_WHY_PERSON;
    return starterkit_note_write(kit);
}

static void t_a_run_file_of_another_folder_starts_no_second_program(ctest_t *test) {
    CHECK(test, gets_a_run_file_of_another_folder() && starterkit_open(kit));
    starterkit_turns(kit, 300);
    CHECK(test, kit->machine.state == STARTER_WAITS && starterkit_alive(kit->noted.process));
    CHECK(test, starterkit_end_process(kit->noted.process) && starterkit_ready(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    starterkit_end(kit);
}

static uint32_t others_alive(void) {
    static starter_program scan;
    const starter_note *own = &kit->machine.note;
    uint32_t count = 0;
    starter_program_init(&scan, "");
    (void)starter_program_any(&scan, own->key);
    for (uint32_t index = 0; index < STARTER_FOUND && scan.found[index].group != 0; index++) {
        const core_str_t value = {scan.found[index].value, scan.found[index].value_len};
        char key[STARTER_NAME];
        (void)snprintf(key, sizeof key, "%llu.", (unsigned long long)own->key);
        if (core_str_starts_with(value, core_str_from_cstr(key)) && (uint64_t)scan.found[index].group != own->process) count++;
    }
    return count;
}

static bool die_at(uint32_t steps, bool *died) {
    int32_t status = 0;
    int32_t child;
    steps_left = steps;
    child = starterkit_apart(kit, die_later);
    for (uint32_t turn = 0; turn < 4000 && waitpid(child, &status, WNOHANG) == 0; turn++) {
        if (starterkit_noted(kit) && kit->noted.stage == STARTER_READY && starterkit_count(kit, "starts", "good") > 0) {
            *died = false;
            return starterkit_kill(child);
        }
        (void)poll(NULL, 0, 1);
    }
    return true;
}

static bool begin_with(bool bad) {
    return starterkit_begin(kit) && starterkit_good(kit, "good") && (!bad || starterkit_bad(kit, "bad"));
}

static void die_and_go_on(ctest_t *test, uint32_t steps, bool with_bad, bool *died) {
    const uint32_t backs = with_bad;
    uint64_t got;
    bool ready;
    CHECK(test, begin_with(with_bad));
    CHECK(test, die_at(steps, died));
    CHECK_EQ_U64(test, starterkit_open(kit) ? steps + 1000 : steps, steps + 1000);
    ready = starterkit_ready(kit);
    got = steps * 1000 + kit->machine.state * 100 + kit->machine.note.stage;
    CHECK_EQ_U64(test, got, steps * 1000 + 103);
    CHECK(test, ready);
    CHECK_EQ_U64(test, others_alive(), 0);
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " back done "), backs);
    CHECK(test, starterkit_count(kit, "starts", "good") <= 2);
    CHECK(test, starterkit_count(kit, "starts", "bad") <= 2);
    CHECK(test, kit->machine.note.backs <= 1);
    starterkit_end(kit);
}

static void die_at_steps(ctest_t *test, uint32_t first, uint32_t stride, bool with_bad) {
    bool died = true;
    uint32_t steps = first;
    for (; died && steps < STEPS_MOST; steps += stride) die_and_go_on(test, steps, with_bad, &died);
    CHECK(test, !died && steps > (with_bad ? 20 : 8));
}

static void t_a_starter_that_dies_at_any_step_starts_it_once_1(ctest_t *test) {
    die_at_steps(test, 0, 3, false);
}

static void t_a_starter_that_dies_at_any_step_starts_it_once_2(ctest_t *test) {
    die_at_steps(test, 1, 3, false);
}

static void t_a_starter_that_dies_at_any_step_starts_it_once_3(ctest_t *test) {
    die_at_steps(test, 2, 3, false);
}

static void t_a_starter_that_dies_while_going_back_ends_with_the_good_one_1(ctest_t *test) {
    die_at_steps(test, 0, 6, true);
}

static void t_a_starter_that_dies_while_going_back_ends_with_the_good_one_2(ctest_t *test) {
    die_at_steps(test, 1, 6, true);
}

static void t_a_starter_that_dies_while_going_back_ends_with_the_good_one_3(ctest_t *test) {
    die_at_steps(test, 2, 6, true);
}

static void t_a_starter_that_dies_while_going_back_ends_with_the_good_one_4(ctest_t *test) {
    die_at_steps(test, 3, 6, true);
}

static void t_a_starter_that_dies_while_going_back_ends_with_the_good_one_5(ctest_t *test) {
    die_at_steps(test, 4, 6, true);
}

static void t_a_starter_that_dies_while_going_back_ends_with_the_good_one_6(ctest_t *test) {
    die_at_steps(test, 5, 6, true);
}

static void t_a_start_cut_off_three_times_is_a_crash(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_good(kit, "new"));
    CHECK(test, starterkit_runs(kit));
    kit->noted = kit->machine.note;
    CHECK(test, starterkit_stop(kit));
    kit->noted.cuts = 2;
    memcpy(kit->noted.boot, "another", sizeof "another");
    CHECK(test, starterkit_note_write(kit) && starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "new\ngood\n");
    starterkit_end(kit);
}

static bool helper_begins(const char *before) {
    static char script[512];
    (void)snprintf(script, sizeof script,
                   "#!/bin/sh\necho lead >>\"$1/starts\"\n%s sleep 50 &\necho $! >\"$1/helper\"\necho ready >&3\n"
                   "exec sleep 60\n", before);
    return starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_take(kit, script);
}

static uint64_t helper(void) {
    uint64_t number = 0;
    for (const char *digit = starterkit_read(kit, "helper"); *digit >= '0' && *digit <= '9'; digit++) {
        number = number * 10u + (uint64_t)(*digit - '0');
    }
    return number;
}

static bool dies_soon(uint64_t process) {
    for (uint32_t turn = 0; turn < 4000 && starterkit_alive(process); turn++) (void)poll(NULL, 0, 1);
    return !starterkit_alive(process);
}

static void t_helpers_end_with_an_own_program(ctest_t *test) {
    CHECK(test, helper_begins("") && starterkit_runs(kit) && helper() > 1 && starterkit_alive(helper()));
    CHECK(test, starterkit_end_process(kit->machine.note.process) && starterkit_until_starts(kit, "lead\nold\n"));
    CHECK(test, dies_soon(helper()));
    starterkit_end(kit);
}

static void t_helpers_end_with_a_found_program(ctest_t *test) {
    CHECK(test, helper_begins("") && starterkit_dies(kit) > 0 && helper() > 1 && starterkit_alive(helper()));
    CHECK(test, starterkit_runs(kit) && kit->machine.note.process == kit->noted.process);
    CHECK(test, starterkit_end_process(kit->noted.process) && starterkit_until_starts(kit, "lead\nold\n"));
    CHECK(test, dies_soon(helper()));
    starterkit_end(kit);
}

static void stays_alone(ctest_t *test, const char *before) {
    uint64_t left;
    CHECK(test, helper_begins(before) && starterkit_dies(kit) > 0);
    left = helper();
    CHECK(test, left > 1 && starterkit_alive(left) && starterkit_runs(kit));
    CHECK(test, starterkit_end_process(kit->noted.process) && starterkit_until_starts(kit, "lead\nold\n"));
    starterkit_turns(kit, 200);
    CHECK(test, starterkit_alive(left) && starterkit_end_process(left));
    starterkit_end(kit);
}

static void t_a_group_without_the_mark_of_the_run_is_left_alone(ctest_t *test) {
    stays_alone(test, "env -i");
}

static void t_a_group_with_the_mark_of_another_run_is_left_alone(ctest_t *test) {
    stays_alone(test, "STARTER_RUN=${STARTER_RUN}9");
}

static void t_orders_after_the_machine_went_off_blame_nobody(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_good(kit, "good"));
    CHECK(test, starterkit_dies(kit) > 0 && starterkit_end_process(kit->noted.process));
    memcpy(kit->noted.boot, "another", sizeof "another");
    CHECK(test, starterkit_note_write(kit) && starterkit_good(kit, "next") && starterkit_order(kit, "back"));
    CHECK_EQ_U64(test, starterkit_count(kit, "run", "\nboot another\n"), 1);
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\ngood\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "run", "\nboot another\n"), 0);
    starterkit_end(kit);
}

static int64_t no_room(void *ctx, int file, const void *bytes, size_t count) {
    (void)ctx;
    (void)file;
    (void)bytes;
    (void)count;
    return -(int64_t)ENOSPC;
}

static void t_a_word_that_cannot_be_written_down_counts_for_this_starter(ctest_t *test) {
    CHECK(test, starterkit_begin(kit));
    CHECK(test, starterkit_take(kit, "#!/bin/sh\nwhile [ ! -e \"$1/go\" ]; do sleep 0.02; done\necho ready >&3\nexec sleep 60\n"));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_LIVE, STARTER_RUNS));
    dying = posix_fs_sys_libc;
    dying.write = no_room;
    kit->machine.folders[0].sys = &dying;
    CHECK(test, starterkit_write(kit, "go", "") && starterkit_ready(kit));
    CHECK_EQ_STR(test, kit->machine.said, "the file run cannot be written");
    CHECK_EQ_U64(test, starterkit_count(kit, "run", " runs "), 1);
    CHECK(test, !starter_program_peek(&kit->machine.program));
    kit->machine.folders[0].sys = &posix_fs_sys_libc;
    starterkit_end(kit);
}

CTEST_SUITE("starter_death",
            {"the_program_goes_on_and_a_new_starter_finds_it", t_the_program_goes_on_and_a_new_starter_finds_it},
            {"a_program_that_cannot_be_heard_is_not_taken_as_late", t_a_program_that_cannot_be_heard_is_not_taken_as_late},
            {"a_new_starter_can_end_what_it_found", t_a_new_starter_can_end_what_it_found},
            {"ready_said_without_a_starter_is_heard_by_the_next", t_ready_said_without_a_starter_is_heard_by_the_next},
            {"a_process_number_of_somebody_else_is_left_alone", t_a_process_number_of_somebody_else_is_left_alone},
            {"a_number_that_a_thread_has_now_does_not_stop_it", t_a_number_that_a_thread_has_now_does_not_stop_it},
            {"a_run_file_of_another_folder_touches_no_program", t_a_run_file_of_another_folder_touches_no_program},
            {"a_moved_folder_goes_on_when_its_program_has_ended", t_a_moved_folder_goes_on_when_its_program_has_ended},
            {"a_run_file_of_another_folder_starts_no_second_program", t_a_run_file_of_another_folder_starts_no_second_program},
            {"a_starter_that_dies_at_any_step_starts_it_once_1", t_a_starter_that_dies_at_any_step_starts_it_once_1},
            {"a_starter_that_dies_at_any_step_starts_it_once_2", t_a_starter_that_dies_at_any_step_starts_it_once_2},
            {"a_starter_that_dies_at_any_step_starts_it_once_3", t_a_starter_that_dies_at_any_step_starts_it_once_3},
            {"a_starter_that_dies_while_going_back_ends_with_the_good_one_1", t_a_starter_that_dies_while_going_back_ends_with_the_good_one_1},
            {"a_starter_that_dies_while_going_back_ends_with_the_good_one_2", t_a_starter_that_dies_while_going_back_ends_with_the_good_one_2},
            {"a_starter_that_dies_while_going_back_ends_with_the_good_one_3", t_a_starter_that_dies_while_going_back_ends_with_the_good_one_3},
            {"a_starter_that_dies_while_going_back_ends_with_the_good_one_4", t_a_starter_that_dies_while_going_back_ends_with_the_good_one_4},
            {"a_starter_that_dies_while_going_back_ends_with_the_good_one_5", t_a_starter_that_dies_while_going_back_ends_with_the_good_one_5},
            {"a_starter_that_dies_while_going_back_ends_with_the_good_one_6", t_a_starter_that_dies_while_going_back_ends_with_the_good_one_6},
            {"a_start_cut_off_three_times_is_a_crash", t_a_start_cut_off_three_times_is_a_crash},
            {"helpers_end_with_an_own_program", t_helpers_end_with_an_own_program},
            {"helpers_end_with_a_found_program", t_helpers_end_with_a_found_program},
            {"a_group_without_the_mark_of_the_run_is_left_alone", t_a_group_without_the_mark_of_the_run_is_left_alone},
            {"a_group_with_the_mark_of_another_run_is_left_alone", t_a_group_with_the_mark_of_another_run_is_left_alone},
            {"orders_after_the_machine_went_off_blame_nobody", t_orders_after_the_machine_went_off_blame_nobody},
            {"a_word_that_cannot_be_written_down_counts_for_this_starter", t_a_word_that_cannot_be_written_down_counts_for_this_starter})
