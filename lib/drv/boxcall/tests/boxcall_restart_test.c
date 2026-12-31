#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/boxcall/boxcall.h"
#include "lib/drv/boxrun/boxrun.h"
#include "lib/fmt/boxorder/boxorder.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { AGENTS = 10, SINGLE = 100, RESTARTS = 4, PATH_BYTES = 512, TEXT_BYTES = 2048, NAME_BYTES = 64, OWNER = 0700, MODE = 0600, WALL_MS = 20000 };
enum { ROUND_MS = 5, DONE = 0, WRONG = 9, MOST_ROUNDS = 4000, MOST_STEPS = 60, LEAST_STEPS = 14 };

static char home[PATH_BYTES];
static char folder[PATH_BYTES];
static posix_fs_t box_files;
static posix_fs_t note_files;
static pflock hold;
static boxcall call;
static posix_fs_sys_t stepping;
static uint32_t steps_left;

static void step(void) {
    if (steps_left > 0u && --steps_left == 0u) {
        (void)pproc_sys_libc.kill(NULL, 0, SIGKILL);
        (void)poll(NULL, 0, -1);
    }
}

static int64_t step_rename(void *ctx, int32_t folder_fd, const char *from, const char *into) {
    step();
    return posix_fs_sys_libc.renameat(ctx, folder_fd, from, into);
}

static int64_t no_sync(void *ctx, int32_t file) {
    (void)ctx;
    (void)file;
    return 0;
}

static int64_t step_unlink(void *ctx, int32_t folder_fd, const char *name) {
    step();
    return posix_fs_sys_libc.unlinkat(ctx, folder_fd, name);
}

static void run_keeper(void *ctx, const char *word, const char *key) {
    static char words[4][PATH_BYTES] = {"boxkeep"};
    char *const list[] = {words[0], words[1], words[2], words[3], NULL};
    pid_t child;
    (void)ctx;
    (void)snprintf(words[1], sizeof words[1], "%s", word);
    (void)snprintf(words[2], sizeof words[2], "%s", folder);
    (void)snprintf(words[3], sizeof words[3], "%s", key);
    step();
    child = fork();
    if (child == 0) {
        _exit(boxrun_main(4, list));
    }
    (void)waitpid(child, NULL, 0);
    step();
}

static bool open_all(void) {
    stepping = posix_fs_sys_libc;
    stepping.renameat = step_rename;
    stepping.unlinkat = step_unlink;
    stepping.fsync = no_sync;
    call.files = posix_fs_port(&box_files);
    call.lock = pflock_port(&hold);
    call.runner.run = run_keeper;
    call.folder = core_str_from_cstr(folder);
    return posix_fs_open(&box_files, &stepping, NULL, (posix_fs_dir_t){folder, OWNER}) == PORTS_KFS_OK
           && posix_fs_open(&note_files, &stepping, NULL, (posix_fs_dir_t){home, OWNER}) == PORTS_KFS_OK && pflock_init_real(&hold);
}

static bool put(ports_kfs_t files, const char *name, const void *bytes, size_t count) {
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, MODE) == PORTS_KFS_OK;
}

static core_str_t get(ports_kfs_t files, const char *name) {
    static char bytes[TEXT_BYTES + ATTEMPTFILE_CLOSED_BYTES];
    size_t count = 0;
    ports_kfs_err_t result = files.ops->read_all(files.ctx, core_str_from_cstr(name), (ports_room_t){bytes, sizeof bytes - 1u}, &count);
    count = result == PORTS_KFS_OK ? count : 0u;
    bytes[count] = '\0';
    return (core_str_t){bytes, count};
}

static bool note_of(const attemptfile_key *key, attemptfile_end *end) {
    char name[NAME_BYTES];
    (void)snprintf(name, sizeof name, "note-%d", (int32_t)key->seq);
    return attemptfile_end_read(get(posix_fs_port(&note_files), name), end);
}

static bool store_note(const attemptfile_key *key, const attemptfile_end *end) {
    char name[NAME_BYTES];
    uint8_t bytes[ATTEMPTFILE_END_BYTES];
    (void)snprintf(name, sizeof name, "note-%d", (int32_t)key->seq);
    return attemptfile_end_write(bytes, end) && put(posix_fs_port(&note_files), name, bytes, sizeof bytes);
}

static size_t order_text(char *text, const attemptfile_key *key) {
    static char words[5][TEXT_BYTES] = {"", "ONLY=this", "/bin/sh", "-c", ""};
    static boxorder order;
    int32_t number = (int32_t)key->seq;
    (void)snprintf(words[0], sizeof words[0], "%s", folder);
    (void)snprintf(words[4], sizeof words[4], "echo start %d >> ../witness; sleep 0.%d; echo end %d >> ../witness; exit %d", number,
                   number < SINGLE ? number % 10 : 0, number, number);
    order.cwd = words[0];
    order.environment[0] = words[1];
    order.arguments[0] = words[2];
    order.arguments[1] = words[3];
    order.arguments[2] = words[4];
    return boxorder_write(text, &order);
}

static bool write_order(const attemptfile_key *key) {
    static char text[BOXORDER_TEXT_BYTES];
    char name[BOXORDER_NAME_BYTES];
    char spec_name[ATTEMPTFILE_NAME_BYTES];
    uint8_t bytes[ATTEMPTFILE_SPEC_BYTES];
    attemptfile_spec spec = {.key = *key, .job = 1, .wall_limit_ms = WALL_MS};
    size_t count = order_text(text, key);
    return count > 0u && sha256_of(text, count, spec.spec_digest) && attemptfile_spec_write(bytes, &spec)
           && boxorder_name(name, key, BOXORDER_ORDER) && attemptfile_name_write(spec_name, key, ATTEMPTFILE_SPEC)
           && put(call.files, name, text, count) && put(call.files, spec_name, bytes, sizeof bytes);
}

static bool close_key(const attemptfile_key *key) {
    static attemptfile_closed closed;
    static uint8_t next[ATTEMPTFILE_CLOSED_BYTES];
    core_str_t text = get(call.files, "closed");
    memset(&closed, 0, sizeof closed);
    if (text.len > 0u && !attemptfile_closed_read(text, &closed)) {
        return false;
    }
    return attemptfile_close(&closed, key) && attemptfile_closed_write(next, &closed) && put(call.files, "closed", next, sizeof next);
}

static bool remove_own(const attemptfile_key *key) {
    char name[ATTEMPTFILE_NAME_BYTES];
    for (attemptfile_kind kind = ATTEMPTFILE_SPEC; kind <= ATTEMPTFILE_END; kind++) {
        ports_kfs_err_t result = PORTS_KFS_E_NAME;
        if (attemptfile_name_write(name, key, kind)) {
            result = call.files.ops->remove(call.files.ctx, core_str_from_cstr(name));
        }
        if (result != PORTS_KFS_OK && result != PORTS_KFS_E_NOT_FOUND) {
            return false;
        }
    }
    return true;
}

static bool clean_up(const attemptfile_key *key, bool *open) {
    boxcall_forgotten answer = close_key(key) ? boxcall_forget(&call, key) : BOXCALL_FAILED;
    if (answer == BOXCALL_HELD) {
        *open = true;
        return true;
    }
    return answer == BOXCALL_GONE && remove_own(key);
}

static bool tend(const attemptfile_key *key, bool *open) {
    static attemptfile_end end;
    if (note_of(key, &end)) {
        return clean_up(key, open);
    }
    *open = true;
    switch (boxcall_look(&call, key, &end)) {
        case BOXCALL_MAY_START:
            return write_order(key) && boxcall_order(&call, key, BOXCALL_WORD_START);
        case BOXCALL_SETTLE:
            return boxcall_order(&call, key, BOXCALL_WORD_SETTLE);
        case BOXCALL_ENDED:
            return store_note(key, &end);
        case BOXCALL_WAIT:
            return true;
        default:
            return false;
    }
}

static int32_t live(uint64_t first, uint64_t last) {
    bool open = open_all();
    bool good = open;
    for (int32_t round = 0; round < MOST_ROUNDS && open && good; round++) {
        open = false;
        for (uint64_t seq = first; seq <= last && good; seq++) {
            attemptfile_key key = {seq, 1, 1};
            good = tend(&key, &open);
        }
        (void)poll(NULL, 0, ROUND_MS);
    }
    return good && !open ? DONE : WRONG;
}

static pid_t caller(uint64_t first, uint64_t last, uint32_t steps) {
    pid_t child = fork();
    if (child == 0) {
        (void)setpgid(0, 0);
        steps_left = steps;
        _exit(live(first, last));
    }
    (void)setpgid(child, child);
    return child;
}

static int32_t ended_with(pid_t child) {
    int32_t status = 0;
    return waitpid(child, &status, 0) == child && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static uint32_t lines(const char *word, int32_t number) {
    char line[NAME_BYTES];
    uint32_t found = 0;
    int32_t length = snprintf(line, sizeof line, "%s %d\n", word, number);
    for (const char *place = strstr(get(posix_fs_port(&note_files), "witness").ptr, line); place != NULL; place = strstr(place + length, line)) {
        found++;
    }
    return found;
}

static void check_agent(ctest_t *test, int32_t number) {
    attemptfile_key key = {(uint64_t)number, 1, 1};
    attemptfile_end end = {0};
    CHECK_EQ_U64(test, lines("start", number), 1);
    CHECK_EQ_U64(test, lines("end", number), 1);
    CHECK(test, note_of(&key, &end));
    CHECK_EQ_I64(test, end.code, number);
    CHECK_EQ_U64(test, end.cause, ATTEMPTFILE_CAUSE_EXIT);
}

static void only_the_list_is_left(ctest_t *test) {
    static ports_kfs_dirent_t entries[4];
    uint32_t count = 0;
    bool more = true;
    CHECK_EQ_I64(test, call.files.ops->list(call.files.ctx, core_str_from_cstr(""), (ports_kfs_page_t){entries, 4, &count, &more}), PORTS_KFS_OK);
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_STR(test, entries[0].name, "closed");
}

static bool all_gone(void) {
    pid_t child = waitpid(-1, NULL, 0);
    while (child > 0) {
        child = waitpid(-1, NULL, 0);
    }
    return errno == ECHILD;
}

static void begin(ctest_t *test) {
    const char *own = getenv("TMPDIR");
    CHECK(test, own != NULL && snprintf(home, sizeof home, "%s/work", own) < PATH_BYTES);
    CHECK(test, snprintf(folder, sizeof folder, "%s/box", home) < PATH_BYTES);
    CHECK(test, mkdir(home, OWNER) == 0 && mkdir(folder, OWNER) == 0 && prctl(PR_SET_CHILD_SUBREAPER, 1) == 0);
}

static void t_ten_agents_survive_four_restarts(ctest_t *test) {
    static const int32_t lives_ms[RESTARTS] = {15, 60, 150, 250};
    begin(test);
    for (int32_t restart = 0; restart < RESTARTS; restart++) {
        pid_t child = caller(1, AGENTS, 0);
        (void)poll(NULL, 0, lives_ms[restart]);
        CHECK_EQ_I64(test, pproc_sys_libc.kill(NULL, -child, SIGKILL), 0);
        CHECK_EQ_I64(test, ended_with(child), -1);
    }
    CHECK_EQ_I64(test, ended_with(caller(1, AGENTS, 0)), DONE);
    CHECK(test, all_gone() && open_all());
    for (int32_t number = 1; number <= AGENTS; number++) {
        check_agent(test, number);
    }
    only_the_list_is_left(test);
}

static void t_a_caller_killed_at_any_of_its_steps_loses_nothing(ctest_t *test) {
    int32_t ended = -1;
    uint32_t steps = 0;
    begin(test);
    while (ended != DONE && steps < MOST_STEPS) {
        steps++;
        ended = ended_with(caller(SINGLE + steps, SINGLE + steps, steps));
        CHECK(test, ended == -1 || ended == DONE);
        CHECK_EQ_I64(test, ended_with(caller(SINGLE + steps, SINGLE + steps, 0)), DONE);
    }
    CHECK(test, steps > LEAST_STEPS && steps < MOST_STEPS);
    CHECK(test, all_gone() && open_all());
    for (uint32_t place = 1; place <= steps; place++) {
        check_agent(test, SINGLE + (int32_t)place);
    }
    only_the_list_is_left(test);
}

CTEST_SUITE("boxcall_restart", {"a_caller_killed_at_any_of_its_steps_loses_nothing", t_a_caller_killed_at_any_of_its_steps_loses_nothing},
            {"ten_agents_survive_four_restarts", t_ten_agents_survive_four_restarts})
