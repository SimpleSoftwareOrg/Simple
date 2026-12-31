#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/alivebeat/alivebeat.h"

enum { BEGIN_MS = 1000000, TRIES = 100000, NAME_BYTES = 32, WORDS_BYTES = 64, LONG_PLACE = 200 };

static const char notify[] = "notify.sock";
static char folder[NAME_BYTES];

static bool enter(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "alivebeat.%d", (int)getpid());
    if (chdir(base != NULL ? base : "/tmp") != 0) return false;
    return mkdir(folder, 0700) == 0 && chdir(folder) == 0;
}

static bool leave(void) {
    return chdir("..") == 0 && rmdir(folder) == 0;
}

static int32_t listens(const char *name, size_t letters) {
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    int32_t listener = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    socklen_t length = offsetof(struct sockaddr_un, sun_path);
    if (listener < 0 || letters > sizeof address.sun_path) return listener;
    memcpy(address.sun_path, name, letters);
    length += (socklen_t)letters;
    if (bind(listener, (const struct sockaddr *)(const void *)&address, length) == 0) return listener;
    (void)close(listener);
    return -1;
}

static bool hears(int32_t listener, const char *words) {
    char got[WORDS_BYTES];
    ssize_t size = recv(listener, got, sizeof got, MSG_DONTWAIT);
    return size >= 0 && core_str_eq((core_str_t){got, (size_t)size}, core_str_from_cstr(words));
}

static bool hears_nothing(int32_t listener) {
    char got[WORDS_BYTES];
    return recv(listener, got, sizeof got, MSG_DONTWAIT) < 0;
}

static bool send_short(void *context, core_str_t place, core_str_t words) {
    (void)place;
    return alivebeat_datagram.send(context, core_str_from_cstr(notify), words);
}

static void t_a_real_socket_gets_three_words(ctest_t *test) {
    const alivebeat_settings settings = {core_str_from_cstr("/notify.sock"), core_str_from_cstr("30000000"), {NULL, send_short}};
    alivebeat beat;
    int32_t listener = -1;
    CHECK(test, enter());
    listener = listens(notify, sizeof notify - 1);
    CHECK(test, listener >= 0);
    alivebeat_init(&beat, &settings);
    alivebeat_ready(&beat);
    alivebeat_send(&beat, BEGIN_MS);
    alivebeat_turn_done(&beat);
    alivebeat_send(&beat, BEGIN_MS + 15000);
    CHECK(test, alivebeat_stopping(&beat));
    CHECK(test, hears(listener, "READY=1"));
    CHECK(test, hears(listener, "WATCHDOG=1"));
    CHECK(test, hears(listener, "STOPPING=1"));
    CHECK(test, hears_nothing(listener));
    CHECK_EQ_I64(test, close(listener), 0);
    CHECK_EQ_I64(test, unlink(notify), 0);
    CHECK(test, leave());
}

static void t_a_name_without_a_folder(ctest_t *test) {
    char name[NAME_BYTES] = {0};
    core_str_t place = {name, 0};
    int32_t listener = -1;
    (void)snprintf(name, sizeof name, "@alivebeat.%d", (int)getpid());
    place.len = strlen(name);
    name[0] = '\0';
    listener = listens(name, place.len);
    CHECK(test, listener >= 0);
    name[0] = '@';
    CHECK(test, alivebeat_datagram.send(NULL, place, core_str_from_cstr("WATCHDOG=1")));
    CHECK(test, hears(listener, "WATCHDOG=1"));
    CHECK_EQ_I64(test, close(listener), 0);
}

static void t_nobody_listens(ctest_t *test) {
    CHECK(test, enter());
    CHECK(test, !alivebeat_datagram.send(NULL, core_str_from_cstr(notify), core_str_from_cstr("READY=1")));
    CHECK(test, leave());
}

static bool reaches(const char *letters, size_t count) {
    int32_t listener = listens(letters, count);
    char name[ALIVEBEAT_PLACE_MOST + 2] = {0};
    bool heard = listener >= 0 && alivebeat_datagram.send(NULL, (core_str_t){letters, count}, core_str_from_cstr("READY=1"));
    memcpy(name, letters, count);
    heard = heard && hears(listener, "READY=1");
    return close(listener) == 0 && unlink(name) == 0 && heard;
}

static void t_the_longest_place_has_107_bytes(ctest_t *test) {
    char letters[LONG_PLACE];
    memset(letters, 'a', sizeof letters);
    CHECK(test, enter());
    CHECK(test, reaches(letters, 107));
    CHECK(test, !reaches(letters, 108));
    CHECK(test, !alivebeat_datagram.send(NULL, (core_str_t){letters, sizeof letters}, core_str_from_cstr("READY=1")));
    CHECK(test, !alivebeat_datagram.send(NULL, (core_str_t){NULL, 0}, core_str_from_cstr("READY=1")));
    CHECK(test, leave());
}

static void t_the_longest_text_has_32_bytes(ctest_t *test) {
    static const char longest[] = "STATUS=abcdefghijklmnopqrstuvwxy";
    static const char longer[] = "STATUS=abcdefghijklmnopqrstuvwxyz";
    int32_t listener = -1;
    CHECK(test, enter());
    listener = listens(notify, sizeof notify - 1);
    CHECK(test, listener >= 0);
    CHECK(test, alivebeat_datagram.send(NULL, core_str_from_cstr(notify), core_str_from_cstr(longest)));
    CHECK(test, hears(listener, longest));
    CHECK(test, !alivebeat_datagram.send(NULL, core_str_from_cstr(notify), core_str_from_cstr(longer)));
    CHECK(test, !alivebeat_datagram.send(NULL, core_str_from_cstr(notify), core_str_from_cstr("")));
    CHECK(test, hears_nothing(listener));
    CHECK_EQ_I64(test, close(listener), 0);
    CHECK_EQ_I64(test, unlink(notify), 0);
    CHECK(test, leave());
}

static void t_a_full_socket_does_not_wait(ctest_t *test) {
    int32_t listener = -1;
    uint32_t taken = 0;
    CHECK(test, enter());
    listener = listens(notify, sizeof notify - 1);
    CHECK(test, listener >= 0);
    while (taken < TRIES && alivebeat_datagram.send(NULL, core_str_from_cstr(notify), core_str_from_cstr("WATCHDOG=1"))) taken++;
    CHECK(test, taken > 0 && taken < TRIES);
    CHECK_EQ_I64(test, close(listener), 0);
    CHECK_EQ_I64(test, unlink(notify), 0);
    CHECK(test, leave());
}

CTEST_SUITE("alivebeat_real",
            {"a_real_socket_gets_three_words", t_a_real_socket_gets_three_words},
            {"a_name_without_a_folder", t_a_name_without_a_folder},
            {"nobody_listens", t_nobody_listens},
            {"the_longest_place_has_107_bytes", t_the_longest_place_has_107_bytes},
            {"the_longest_text_has_32_bytes", t_the_longest_text_has_32_bytes},
            {"a_full_socket_does_not_wait", t_a_full_socket_does_not_wait})
