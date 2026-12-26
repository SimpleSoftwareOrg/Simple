#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxargs/boxargs.h"

enum { PATH_BYTES = 256, SAID_BYTES = 1024, WAIT_MS = 5000, OWNER = 0700 };

typedef struct started {
    pid_t process;
    int out;
} started;

static const char *const programs[] = {"/usr/bin/bwrap", "/usr/local/bin/bwrap"};
static char shell[] = "/usr/bin/bash";

static const char *program;
static char folder[PATH_BYTES];
static char given[PATH_BYTES];
static char made[PATH_BYTES];
static char hidden[PATH_BYTES];
static char said[SAID_BYTES];
static boxargs box;
static boxargs_list list;

static void run_words(char *const *words, int out) {
    if (dup2(out, STDOUT_FILENO) >= 0) {
        (void)execv(words[0][0] == '/' ? words[0] : program, words);
    }
    _exit(127);
}

static void hold_words(char *const *words, int out) {
    pid_t inner = fork();
    if (inner == 0) {
        run_words(words, out);
    }
    (void)close(out);
    (void)waitpid(inner, NULL, 0);
    _exit(0);
}

static started start(char *const *words, bool held) {
    int ends[2];
    started run = {-1, -1};
    if (pipe(ends) != 0 || fcntl(ends[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(ends[1], F_SETFD, FD_CLOEXEC) != 0) {
        return run;
    }
    run = (started){fork(), ends[0]};
    if (run.process == 0) {
        if (held) {
            hold_words(words, ends[1]);
        }
        run_words(words, ends[1]);
    }
    (void)close(ends[1]);
    return run;
}

static bool hear(int out, size_t *len) {
    struct pollfd waiting = {out, POLLIN, 0};
    ssize_t count;
    if (*len + 1u >= sizeof said || poll(&waiting, 1, WAIT_MS) != 1) {
        return false;
    }
    count = read(out, said + *len, sizeof said - 1u - *len);
    *len += count > 0 ? (size_t)count : 0u;
    said[*len] = '\0';
    return count > 0;
}

static int run_to_end(char *const *words) {
    started run = start(words, false);
    size_t len = 0;
    int status = -1;
    said[0] = '\0';
    while (hear(run.out, &len)) {
    }
    (void)close(run.out);
    return run.process > 0 && waitpid(run.process, &status, 0) == run.process ? status : -1;
}

static const char *no_boxes_here(void) {
    static char *const smallest[] = {"bwrap", "--unshare-user", "--unshare-pid", "--unshare-net", "--ro-bind", "/", "/", "/usr/bin/true", NULL};
    for (size_t place = 0; program == NULL && place < sizeof programs / sizeof programs[0]; place++) {
        program = access(programs[place], X_OK) == 0 ? programs[place] : NULL;
    }
    if (program == NULL || access(shell, X_OK) != 0) {
        return "bubblewrap or bash is not installed here";
    }
    return run_to_end(smallest) == 0 ? "" : "this place refuses every box, also the smallest one";
}

static bool write_file(const char *path, const char *words) {
    FILE *file = fopen(path, "we");
    return file != NULL && fputs(words, file) >= 0 && fclose(file) == 0;
}

static bool lay_files(void) {
    static char path[PATH_BYTES + 32];
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "%s/boxargs_%d", base != NULL && base[0] == '/' ? base : "/tmp", (int)getpid());
    (void)snprintf(given, sizeof given, "%s/given", folder);
    (void)snprintf(made, sizeof made, "%s/made", folder);
    (void)snprintf(hidden, sizeof hidden, "%s/hidden", folder);
    (void)snprintf(path, sizeof path, "%s/words", given);
    return mkdir(folder, OWNER) == 0 && mkdir(given, OWNER) == 0 && mkdir(made, OWNER) == 0 && write_file(path, "given words\n")
        && write_file(hidden, "hidden words\n") && snprintf(path, sizeof path, "%s/scratch", given) > 0 && mkdir(path, OWNER) == 0;
}

static void remove_files(void) {
    static char path[PATH_BYTES + 32];
    static const char *const names[] = {"given/words", "given/scratch", "given", "made/result", "made", "hidden", "."};
    for (size_t place = 0; place < sizeof names / sizeof names[0]; place++) {
        (void)snprintf(path, sizeof path, "%s/%s", folder, names[place]);
        (void)remove(path);
    }
    (void)rmdir(folder);
}

static void fill_box(void) {
    box = (boxargs){
        .work = "/given",
        .limits = {10000, 10000, 1073741824, 64, 256},
        .mounts = {
            {.to = "/given/scratch", .size = 65536, .access = BOXARGS_MEMORY},
            {.from = made, .to = "/made", .access = BOXARGS_WRITABLE},
            {.from = given, .to = "/given", .access = BOXARGS_READ_ONLY},
            {.from = "/usr", .to = "/usr", .access = BOXARGS_READ_ONLY},
            {.from = "/lib", .to = "/lib", .access = BOXARGS_READ_ONLY},
            {.from = "/lib64", .to = "/lib64", .access = BOXARGS_READ_ONLY},
        },
        .pairs = {{"PLANTED", "--share-net"}},
        .mount_count = access("/lib64", F_OK) == 0 ? 6u : 5u,
        .pair_count = 1,
    };
}

static bool ready(ctest_t *test) {
    const char *reason = no_boxes_here();
    if (reason[0] != '\0') {
        (void)fprintf(stderr, "SKIPPED: %s\n", reason);
        CHECK_EQ_U64(test, list.count, 0);
        return false;
    }
    CHECK(test, lay_files());
    fill_box();
    return true;
}

static void in_the_box(ctest_t *test, char *const *command, const char *wanted) {
    CHECK_EQ_U64(test, boxargs_make(&list, &box, command, NULL), BOXARGS_FINE);
    CHECK_EQ_I64(test, run_to_end(list.words), 0);
    CHECK_EQ_STR(test, said, wanted);
}

static void t_only_the_named_files_are_there(ctest_t *test) {
    static char script[] = "for name in /*; do [ $name = /lib64 ] || echo $name; done; cat words; [ -e \"$1\" ] || echo no other file\n"
                           "echo new > words || echo read-only; echo new > /new || echo closed root\n"
                           "echo result > /made/result; echo kept > scratch/kept; cat scratch/kept; echo $HOSTNAME; set -- /proc/[0-9]*; echo $#";
    static char *const command[] = {shell, "-c", script, "script", hidden, NULL};
    static char path[PATH_BYTES + 32];
    struct stat result;
    if (!ready(test)) {
        return;
    }
    in_the_box(test, command, "/given\n/lib\n/made\n/proc\n/usr\ngiven words\nno other file\nread-only\nclosed root\nkept\nbox\n2\n");
    (void)snprintf(path, sizeof path, "%s/result", made);
    CHECK(test, stat(path, &result) == 0 && result.st_size == 7);
    (void)snprintf(path, sizeof path, "%s/scratch/kept", given);
    CHECK(test, stat(path, &result) != 0);
    remove_files();
}

static void t_only_the_named_values_are_there(ctest_t *test) {
    static char *const command[] = {"/usr/bin/env", NULL};
    if (!ready(test)) {
        return;
    }
    CHECK(test, setenv("PLANTED", "outside", 1) == 0 && setenv("PLANTED_KEY", "outside", 1) == 0);
    in_the_box(test, command, "PLANTED=--share-net\nPWD=/given\n");
    remove_files();
}

static uint32_t listen_outside(int *listener) {
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr = {htonl(INADDR_LOOPBACK)}};
    socklen_t len = sizeof address;
    *listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (*listener < 0 || bind(*listener, (const struct sockaddr *)&address, len) != 0 || listen(*listener, 4) != 0
        || getsockname(*listener, (struct sockaddr *)&address, &len) != 0) {
        return 0;
    }
    return ntohs(address.sin_port);
}

static void t_no_socket_to_outside_opens(ctest_t *test) {
    static char script[] = "(exec 3<>/dev/tcp/127.0.0.1/$1) && echo open || echo shut";
    static char far[] = "(exec 3<>/dev/tcp/192.0.2.1/9) && echo open || echo shut; tail -n +3 /proc/net/dev | cut -d: -f1 | tr -d ' '";
    static char port[16];
    static char *const near_command[] = {shell, "-c", script, "script", port, NULL};
    static char *const far_command[] = {shell, "-c", far, NULL};
    int listener;
    if (!ready(test)) {
        return;
    }
    (void)snprintf(port, sizeof port, "%u", listen_outside(&listener));
    CHECK_EQ_I64(test, run_to_end(near_command), 0);
    CHECK_EQ_STR(test, said, "open\n");
    in_the_box(test, near_command, "shut\n");
    in_the_box(test, far_command, "shut\nlo\n");
    (void)close(listener);
    remove_files();
}

static void t_nothing_is_left_when_the_parent_ends(ctest_t *test) {
    static char *const command[] = {shell, "-c", "sleep 8 & (sleep 8 & echo up); sleep 8", NULL};
    started run;
    size_t len = 0;
    if (!ready(test)) {
        return;
    }
    CHECK_EQ_U64(test, boxargs_make(&list, &box, command, NULL), BOXARGS_FINE);
    run = start(list.words, true);
    CHECK(test, hear(run.out, &len));
    CHECK_EQ_STR(test, said, "up\n");
    CHECK(test, kill(run.process, SIGKILL) == 0 && waitpid(run.process, NULL, 0) == run.process);
    CHECK_EQ_I64(test, poll(&(struct pollfd){run.out, POLLIN, 0}, 1, WAIT_MS), 1);
    CHECK(test, !hear(run.out, &len));
    CHECK_EQ_U64(test, len, 3);
    (void)close(run.out);
    remove_files();
}

static void t_the_installed_program_tells_its_version(ctest_t *test) {
    static char *const asking[] = {"bwrap", "--version", NULL};
    boxargs_versions versions;
    if (!ready(test)) {
        return;
    }
    CHECK_EQ_I64(test, run_to_end(asking), 0);
    CHECK(test, boxargs_version(core_str_from_cstr(said), &versions) != BOXARGS_NO_VERSION);
    (void)fprintf(stderr, "installed: %s", said);
    remove_files();
}

CTEST_SUITE("boxargs_program", {"only_the_named_files_are_there", t_only_the_named_files_are_there},
            {"only_the_named_values_are_there", t_only_the_named_values_are_there},
            {"no_socket_to_outside_opens", t_no_socket_to_outside_opens},
            {"nothing_is_left_when_the_parent_ends", t_nothing_is_left_when_the_parent_ends},
            {"the_installed_program_tells_its_version", t_the_installed_program_tells_its_version})
