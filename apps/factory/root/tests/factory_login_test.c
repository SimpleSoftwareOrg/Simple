#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/root/factory_login.h"
#include "ctest/ctest.h"

enum { NAME_ROOM = 64, OPEN_DIR = 0775 };

static char room[NAME_ROOM];
static char file[NAME_ROOM];
static const factory_model_port port = {.sys = &factory_model_sys_libc};

static bool made(void) {
    FILE *login;
    (void)snprintf(room, sizeof room, "%s", "login-test-XXXXXX");
    if (mkdtemp(room) == NULL || chmod(room, OPEN_DIR) != 0) return false;
    (void)snprintf(file, sizeof file, "%s/hosts.yml", room);
    login = fopen(file, "w");
    return login != NULL && fclose(login) == 0;
}

static bool refused(mode_t mode) {
    const char *said;
    if (chmod(file, mode) != 0) return false;
    said = factory_login_refusal(&port, file);
    return said != NULL && strstr(said, "hosts.yml") != NULL && strstr(said, "0600") != NULL;
}

static bool taken(mode_t mode) {
    return chmod(file, mode) == 0 && factory_login_refusal(&port, file) == NULL;
}

static void gone(void) {
    (void)unlink(file);
    (void)rmdir(room);
}

static void t_only_the_mode_of_the_login_file_counts(ctest_t *test) {
    CHECK(test, made());
    CHECK(test, taken(0600) && taken(0400) && taken(0700));
    CHECK(test, refused(0640) && refused(0604) && refused(0644));
    CHECK(test, refused(0620) && refused(0602) && refused(0610));
    gone();
}

static void t_no_login_file_is_no_refusal(ctest_t *test) {
    CHECK(test, factory_login_refusal(&port, "no-such-directory/hosts.yml") == NULL);
    CHECK(test, factory_login_refusal(NULL, "hosts.yml") != NULL);
}

CTEST_SUITE("factory_login",
            {"only_the_mode_of_the_login_file_counts", t_only_the_mode_of_the_login_file_counts},
            {"no_login_file_is_no_refusal", t_no_login_file_is_no_refusal})
