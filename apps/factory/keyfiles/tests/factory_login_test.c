#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/keyfiles/factory_login.h"
#include "ctest/ctest.h"

enum { NAME_ROOM = 256, SAID_ROOM = 512, OPEN_DIR = 0775 };

static char room[NAME_ROOM - sizeof "/hosts.yml"];
static char file[NAME_ROOM];
static char want[SAID_ROOM];
static char words[SAID_ROOM];
static core_buf_t said;
static const factory_model_port port = {.sys = &factory_model_sys_libc};

static bool made(void) {
    const char *base = getenv("TMPDIR");
    FILE *login;
    (void)snprintf(room, sizeof room, "%s/factory-login-%lld", base != NULL ? base : "/tmp", (long long)getpid());
    if (mkdir(room, OPEN_DIR) != 0 || chmod(room, OPEN_DIR) != 0) return false;
    (void)snprintf(file, sizeof file, "%s/hosts.yml", room);
    login = fopen(file, "w");
    return login != NULL && fclose(login) == 0;
}

static bool refused(uint32_t mode) {
    (void)core_buf_init(&said, words, sizeof words);
    (void)snprintf(want, sizeof want, "; close it with: chmod 600 '%s'\n", file);
    if (chmod(file, mode) != 0 || !factory_login_refused(&port, file, &said)) return false;
    return strstr(core_buf_cstr(&said), want) != NULL;
}

static bool taken(uint32_t mode) {
    (void)core_buf_init(&said, words, sizeof words);
    return chmod(file, mode) == 0 && !factory_login_refused(&port, file, &said) && core_buf_cstr(&said)[0] == 0;
}

static void gone(void) {
    (void)unlink(file);
    (void)rmdir(room);
}

static void t_only_the_mode_of_the_login_file_counts(ctest_t *test) {
    static const uint32_t narrow[] = {0600, 0400, 0700};
    static const uint32_t wide[] = {0640, 0604, 0644, 0620, 0602, 0610, 0601};
    CHECK(test, made());
    for (uint32_t index = 0; index < sizeof narrow / sizeof narrow[0]; index++) CHECK(test, taken(narrow[index]));
    for (uint32_t index = 0; index < sizeof wide / sizeof wide[0]; index++) CHECK(test, refused(wide[index]));
    gone();
}

static void t_no_login_file_is_no_refusal(ctest_t *test) {
    (void)core_buf_init(&said, words, sizeof words);
    CHECK(test, !factory_login_refused(&port, "no-such-directory/hosts.yml", &said));
    CHECK_EQ_STR(test, core_buf_cstr(&said), "");
}

CTEST_SUITE("factory_login",
            {"only_the_mode_of_the_login_file_counts", t_only_the_mode_of_the_login_file_counts},
            {"no_login_file_is_no_refusal", t_no_login_file_is_no_refusal})
