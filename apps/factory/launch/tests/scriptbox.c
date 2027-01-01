#include "apps/factory/launch/tests/scriptbox.h"

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include "tools/testtime/until.h"

enum { SCRIPTBOX_PATH = 512, SCRIPTBOX_ENV = 544, SCRIPTBOX_NAME = 64, SCRIPTBOX_WORDS = 7, SCRIPTBOX_NO_SHELL = 127 };
enum { SCRIPTBOX_OWNER = 0700, SCRIPTBOX_DOOR = 0600 };

typedef union scriptbox_address {
    struct sockaddr_un place;
    struct sockaddr any;
} scriptbox_address;

static char scriptbox_top[SCRIPTBOX_PATH];
static char scriptbox_path[SCRIPTBOX_PATH];
static char scriptbox_setting[SCRIPTBOX_PATH];
static char scriptbox_until[SCRIPTBOX_ENV];
static char scriptbox_part[SCRIPTBOX_NAME];

static bool scriptbox_name(const char *name) {
    int size = snprintf(scriptbox_path, sizeof scriptbox_path, "%s/%s", scriptbox_top, name);
    return size > 0 && size < SCRIPTBOX_PATH;
}

static bool scriptbox_lay_file(const scriptbox_file *from) {
    FILE *file = scriptbox_name(from->name) ? fopen(scriptbox_path, "we") : NULL;
    if (file == NULL) return false;
    bool whole = fwrite(from->bytes, 1, from->len, file) == from->len;
    return fclose(file) == 0 && whole && chmod(scriptbox_path, SCRIPTBOX_OWNER) == 0;
}

static bool scriptbox_bind(int door, int folder) {
    scriptbox_address address = {.place = {.sun_family = AF_UNIX}};
    int size = snprintf(address.place.sun_path, sizeof address.place.sun_path, "/proc/self/fd/%d/stand_in.sock", folder);
    if (size <= 0 || (size_t)size >= sizeof address.place.sun_path) return false;
    return bind(door, &address.any, sizeof address.place) == 0;
}

static bool scriptbox_socket_name(const char *folder) {
    int size = snprintf(scriptbox_path, sizeof scriptbox_path, "%s/%s/stand_in.sock", scriptbox_top, folder);
    return size > 0 && size < SCRIPTBOX_PATH;
}

static bool scriptbox_lay_socket(const char *name) {
    int folder = scriptbox_name(name) ? open(scriptbox_path, O_RDONLY) : -1;
    int door = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    const bool laid = folder >= 0 && door >= 0 && scriptbox_bind(door, folder);
    if (folder >= 0) (void)close(folder);
    if (door >= 0) (void)close(door);
    return laid && scriptbox_socket_name(name) && chmod(scriptbox_path, SCRIPTBOX_DOOR) == 0;
}

static bool scriptbox_begin(void) {
    const char *base = getenv("TMPDIR");
    int size = snprintf(scriptbox_top, sizeof scriptbox_top, "%s/scriptbox_%ld", base != NULL && base[0] == '/' ? base : "/tmp", (long)getpid());
    if (size <= 0 || size >= SCRIPTBOX_PATH || mkdir(scriptbox_top, SCRIPTBOX_OWNER) != 0) return false;
    size = snprintf(scriptbox_setting, sizeof scriptbox_setting, "TMPDIR=%s", scriptbox_top);
    if (size <= 0 || size >= SCRIPTBOX_PATH) return false;
    size = snprintf(scriptbox_until, sizeof scriptbox_until, "TESTTIME_UNTIL=%s/until.sh", scriptbox_top);
    return size > 0 && size < SCRIPTBOX_ENV;
}

static bool scriptbox_lay(const scriptbox *box) {
    const scriptbox_file helper = {"until.sh", testtime_until_script, testtime_until_script_len};
    if (!scriptbox_begin()) return false;
    for (size_t index = 0; index < box->folder_count; index++) {
        if (!scriptbox_name(box->folders[index]) || mkdir(scriptbox_path, SCRIPTBOX_OWNER) != 0) return false;
    }
    if (!scriptbox_lay_file(&helper)) return false;
    if (box->socket_folder != NULL && !scriptbox_lay_socket(box->socket_folder)) return false;
    for (size_t index = 0; index < box->file_count; index++) {
        if (!scriptbox_lay_file(&box->files[index])) return false;
    }
    return scriptbox_name(box->script);
}

static scriptbox_end scriptbox_start(const char *part) {
    char with[] = "env";
    char shell[] = "bash";
    char *words[SCRIPTBOX_WORDS] = {with, scriptbox_setting, scriptbox_until, shell, scriptbox_path, scriptbox_part, NULL};
    int status = -1;
    pid_t process;
    if (strlen(part) >= sizeof scriptbox_part) return SCRIPTBOX_NOT_RUN;
    memcpy(scriptbox_part, part, strlen(part) + 1u);
    process = fork();
    if (process == 0) {
        (void)execvp(with, words);
        _exit(SCRIPTBOX_NO_SHELL);
    }
    if (process < 0 || waitpid(process, &status, 0) != process || !WIFEXITED(status)) return SCRIPTBOX_NOT_RUN;
    return WEXITSTATUS(status) == 0 ? SCRIPTBOX_PASSED : SCRIPTBOX_SAID_NO;
}

static bool scriptbox_drop_file(const char *name) {
    return scriptbox_name(name) && unlink(scriptbox_path) == 0;
}

static bool scriptbox_drop_socket(const char *folder) {
    return folder == NULL || (scriptbox_socket_name(folder) && unlink(scriptbox_path) == 0);
}

static bool scriptbox_drop_folder(const char *name) {
    return scriptbox_name(name) && rmdir(scriptbox_path) == 0;
}

static bool scriptbox_drop(const scriptbox *box) {
    size_t left = 0;
    for (size_t index = 0; index < box->file_count; index++) left += scriptbox_drop_file(box->files[index].name) ? 0u : 1u;
    left += scriptbox_drop_file("until.sh") ? 0u : 1u;
    left += scriptbox_drop_socket(box->socket_folder) ? 0u : 1u;
    for (size_t index = box->folder_count; index > 0; index--) left += scriptbox_drop_folder(box->folders[index - 1u]) ? 0u : 1u;
    return rmdir(scriptbox_top) == 0 && left == 0;
}

scriptbox_end scriptbox_run(const scriptbox *box, const char *part) {
    const scriptbox_end end = scriptbox_lay(box) ? scriptbox_start(part) : SCRIPTBOX_NOT_RUN;
    return scriptbox_drop(box) ? end : SCRIPTBOX_NOT_RUN;
}
