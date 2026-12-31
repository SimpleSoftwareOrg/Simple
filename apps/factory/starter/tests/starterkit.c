#include "apps/factory/starter/tests/starterkit.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

extern char *mkdtemp(char *template_name);

enum { WAIT_MS = 8000, TURN_MS = 5, FOLDER_MOST = 60, SCRIPT = 1024 };

starterkit starterkit_bench;

static char *environment[] = {(char[]){"PATH=/usr/bin:/bin"}, (char[]){"STARTER_RUN=1.1"}, NULL};

static uint64_t now_ms(void) {
    static posix_clock_t clock;
    const ports_clock_t steady = posix_clock_port(&clock);
    if (clock.sys == NULL) testfit_sure(posix_clock_init_real(&clock));
    return steady.ops->now_ms(steady.ctx);
}

static bool make_folder(const starterkit *kit, const char *name) {
    static posix_fs_t made;
    char path[STARTER_PATH];
    bool good;
    (void)snprintf(path, sizeof path, "%s/%s", kit->folder, name);
    good = posix_fs_open(&made, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){path, 0700}) == PORTS_KFS_OK;
    if (good) posix_fs_close(&made);
    return good;
}

bool starterkit_begin(starterkit *kit) {
    const char *base = getenv("TMPDIR");
    memset(kit, 0, sizeof *kit);
    if (base == NULL || base[0] != '/' || strlen(base) > FOLDER_MOST) base = "/tmp";
    (void)snprintf(kit->folder, sizeof kit->folder, "%s/starter.XXXXXX", base);
    if (mkdtemp(kit->folder) == NULL) return false;
    kit->words[0] = kit->folder;
    kit->setup = (starter_setup){.folder = kit->folder, .words = kit->words, .environment = environment};
    kit->setup.times = (starter_times){STARTERKIT_LONG_MS, STARTERKIT_LONG_MS, 1000, 20, 80};
    return make_folder(kit, "app");
}

static void remove_folder(const char *folder) {
    const int32_t child = fork();
    if (child == 0) {
        (void)execl("/bin/rm", "rm", "-rf", folder, (char *)NULL);
        _exit(1);
    }
    if (child > 0) (void)waitpid(child, NULL, 0);
}

void starterkit_end(starterkit *kit) {
    if (kit->machine.listener.sys != NULL && punix_is_listening(&kit->machine.listener)) testfit_sure(starterkit_stop(kit));
    remove_folder(kit->folder);
}

bool starterkit_write(const starterkit *kit, const char *name, const char *text) {
    char path[STARTER_PATH];
    FILE *stream;
    bool good;
    (void)snprintf(path, sizeof path, "%s/%s", kit->folder, name);
    stream = fopen(path, "wb");
    if (stream == NULL) return false;
    good = fputs(text, stream) >= 0;
    return fclose(stream) == 0 && good;
}

const char *starterkit_read(starterkit *kit, const char *name) {
    char path[STARTER_PATH];
    FILE *stream;
    size_t bytes = 0;
    (void)snprintf(path, sizeof path, "%s/%s", kit->folder, name);
    stream = fopen(path, "rb");
    if (stream != NULL) {
        bytes = fread(kit->text, 1, sizeof kit->text - 1, stream);
        (void)fclose(stream);
    }
    kit->text[bytes] = '\0';
    return kit->text;
}

uint32_t starterkit_count(starterkit *kit, const char *name, const char *word) {
    uint32_t count = 0;
    for (const char *place = strstr(starterkit_read(kit, name), word); place != NULL; place = strstr(place + 1, word)) count++;
    return count;
}

bool starterkit_put(const starterkit *kit, const char *shelf, const char *script, verbook_digest *digest) {
    static posix_fs_t files;
    char path[STARTER_PATH];
    char name[STARTER_HEX + 1];
    core_buf_t into;
    ports_kfs_t port;
    bool good;
    CORE_BUF_START(&into, name);
    if (!sha256_of(script, strlen(script), digest->bytes)) return false;
    starter_hex_put(&into, digest);
    (void)snprintf(path, sizeof path, "%s/%s", kit->folder, shelf);
    if (posix_fs_open(&files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){path, 0700}) != PORTS_KFS_OK) return false;
    port = posix_fs_port(&files);
    good = port.ops->replace(port.ctx, core_buf_str(&into), (ports_bytes_t){script, strlen(script)}, 0700) == PORTS_KFS_OK;
    posix_fs_close(&files);
    return good;
}

bool starterkit_order(starterkit *kit, const char *order) {
    core_buf_t answer;
    CORE_BUF_START(&answer, kit->text);
    return starter_ask(&kit->other, kit->folder, core_str_from_cstr(order), &answer) &&
           !core_str_starts_with(core_buf_str(&answer), core_str_from_cstr("refused"));
}

bool starterkit_take(starterkit *kit, const char *script) {
    char order[STARTER_ORDER_BYTES];
    verbook_digest digest;
    core_buf_t into;
    if (!starterkit_put(kit, "app", script, &digest)) return false;
    CORE_BUF_START(&into, order);
    core_buf_put_str(&into, core_str_from_cstr("take "));
    starter_hex_put(&into, &digest);
    return starterkit_order(kit, order);
}

static bool take_named(starterkit *kit, const char *name, const char *rest) {
    static char script[SCRIPT];
    (void)snprintf(script, sizeof script, "#!/bin/sh\necho %s >>\"$1/starts\"\n%s\n", name, rest);
    return starterkit_take(kit, script);
}

bool starterkit_good(starterkit *kit, const char *name) {
    return take_named(kit, name, "echo ready >&3\nexec sleep 60");
}

bool starterkit_bad(starterkit *kit, const char *name) {
    return take_named(kit, name, "exit 3");
}

bool starterkit_open(starterkit *kit) {
    return starter_open(&kit->machine, &kit->setup);
}

bool starterkit_ready(starterkit *kit) {
    return starterkit_until(kit, STARTER_LIVE, STARTER_READY);
}

bool starterkit_runs(starterkit *kit) {
    return starterkit_open(kit) && starterkit_ready(kit);
}

bool starterkit_stop(starterkit *kit) {
    bool done;
    starter_end_program(&kit->machine);
    done = starterkit_until(kit, STARTER_DONE, STARTER_IDLE);
    starter_close(&kit->machine);
    return done;
}

bool starterkit_until(starterkit *kit, starter_state state, starter_stage stage) {
    const uint64_t end = now_ms() + WAIT_MS;
    starter_state now = kit->machine.state;
    while (now != state || kit->machine.note.stage != stage) {
        if (now_ms() > end || now == STARTER_DONE) return false;
        now = starter_turn(&kit->machine, TURN_MS);
    }
    return true;
}

bool starterkit_until_starts(starterkit *kit, const char *starts) {
    const uint64_t end = now_ms() + WAIT_MS;
    while (strcmp(starterkit_read(kit, "starts"), starts) != 0) {
        if (now_ms() > end || starter_turn(&kit->machine, TURN_MS) == STARTER_DONE) return false;
    }
    return true;
}

void starterkit_turns(starterkit *kit, uint64_t milliseconds) {
    const uint64_t end = now_ms() + milliseconds;
    bool goes = true;
    while (goes && now_ms() < end) goes = starter_turn(&kit->machine, TURN_MS) != STARTER_DONE;
}

int32_t starterkit_apart(starterkit *kit, void (*before)(starter *self)) {
    const int32_t parent = getpid();
    const int32_t child = fork();
    if (child != 0) return child;
    if (!starterkit_open(kit)) _exit(1);
    if (before != NULL) before(&kit->machine);
    while (starter_turn(&kit->machine, TURN_MS) != STARTER_DONE) {
        if (getppid() != parent) _exit(1);
    }
    starter_close(&kit->machine);
    _exit(0);
}

bool starterkit_kill(int32_t process) {
    return process > 1 && pproc_sys_libc.kill(NULL, process, SIGKILL) == 0 && waitpid(process, NULL, 0) == process;
}

bool starterkit_alive(uint64_t process) {
    static char path[STARTER_PATH];
    static char line[STARTER_PATH];
    FILE *stream;
    const char *state;
    memset(line, 0, sizeof line);
    (void)snprintf(path, sizeof path, "/proc/%llu/stat", (unsigned long long)process);
    stream = fopen(path, "rb");
    if (stream == NULL) return false;
    (void)fread(line, 1, sizeof line - 1, stream);
    (void)fclose(stream);
    state = strrchr(line, ')');
    return state != NULL && state[1] == ' ' && state[2] != 'Z' && state[2] != 'X';
}

bool starterkit_end_process(uint64_t process) {
    int32_t number = 0;
    if (process <= 1 || !pproc_int32_of((int64_t)process, &number) || pproc_sys_libc.kill(NULL, number, SIGKILL) != 0) return false;
    while (starterkit_alive(process)) (void)poll(NULL, 0, 1);
    return true;
}

bool starterkit_noted(starterkit *kit) {
    static char again[STARTER_NOTE_BYTES];
    return starter_note_read(core_str_from_cstr(starterkit_read(kit, "run")), &kit->noted, again);
}

bool starterkit_note_write(const starterkit *kit) {
    static char text[STARTERKIT_TEXT / 8];
    core_buf_t into;
    CORE_BUF_START(&into, text);
    return starter_note_write(&kit->noted, &into) && starterkit_write(kit, "run", text);
}

bool starterkit_wait_noted(starterkit *kit, starter_stage stage, starter_why why) {
    for (uint32_t turn = 0; turn < 4000; turn++) {
        if (starterkit_noted(kit) && kit->noted.stage == stage && kit->noted.why == why) return true;
        (void)poll(NULL, 0, 1);
    }
    return false;
}

int32_t starterkit_dies(starterkit *kit) {
    const int32_t child = starterkit_apart(kit, NULL);
    if (!starterkit_wait_noted(kit, STARTER_READY, STARTER_WHY_NOT) || !starterkit_kill(child)) return 0;
    (void)poll(NULL, 0, 20);
    return child;
}
