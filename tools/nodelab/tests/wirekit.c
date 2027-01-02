#include "tools/nodelab/tests/wirekit.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "tools/nodelab/wiresock.h"

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);

enum { KIT_TURNS = 12 };

wirekit kit;

static uint64_t kit_now(void *context) {
    (void)context;
    return kit.now;
}

static const ports_clock_ops_t kit_clock = {.now_ms = kit_now};

void kit_enter(ctest_t *test) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(kit.folder, sizeof kit.folder, "%s/nodelab.%d", base != NULL ? base : "/tmp", (int)getpid());
    CHECK_EQ_I64(test, mkdir(kit.folder, 0700), 0);
    CHECK_EQ_I64(test, chdir(kit.folder), 0);
}

void kit_leave(ctest_t *test) {
    CHECK_EQ_I64(test, chdir("/"), 0);
    CHECK_EQ_I64(test, rmdir(kit.folder), 0);
}

void kit_listen(ctest_t *test, int32_t backlog) {
    struct sockaddr_un place = {.sun_family = AF_UNIX, .sun_path = "head"};
    kit.head = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
    CHECK_EQ_I64(test, bind(kit.head, (const struct sockaddr *)&place, sizeof place), 0);
    CHECK_EQ_I64(test, listen(kit.head, backlog), 0);
}

void kit_start(ctest_t *test) {
    kit_enter(test);
    kit_listen(test, 32);
    kit.now = 1000;
    kit.wire.path = "head";
    kit.wire.clock = (ports_clock_t){.ops = &kit_clock};
    kit.wire.log = fmemopen(NULL, sizeof kit.log, "w+");
    kit.wire.listener = wiresock_listen("127.0.0.1", 0);
    CHECK(test, kit.wire.log != NULL && kit.wire.listener >= 0);
}

void kit_stop(ctest_t *test) {
    (void)fclose(kit.wire.log);
    CHECK_EQ_I64(test, unlink("head"), 0);
    kit_leave(test);
}

void kit_rules(ctest_t *test, const char *text) {
    static wirerules rules;
    CHECK_EQ_U64(test, wirerules_read(&rules, core_str_from_cstr(text)), 0);
    wireloop_rules(&kit.wire, &rules);
}

void kit_turns(ctest_t *test) {
    for (uint32_t turn = 0; turn < KIT_TURNS; turn++) {
        CHECK(test, wireloop_turn(&kit.wire, 1));
    }
}

int32_t kit_dial(ctest_t *test, uint32_t node, uint16_t port) {
    struct sockaddr_in place = {.sin_family = AF_INET, .sin_addr = {htonl(0x7f000000u + node)}};
    int32_t caller = socket(AF_INET, SOCK_STREAM, 0);
    CHECK_EQ_I64(test, bind(caller, (const struct sockaddr *)&place, sizeof place), 0);
    place.sin_addr.s_addr = htonl(0x7f000001u);
    place.sin_port = htons(port != 0 ? port : wiresock_port(kit.wire.listener));
    CHECK_EQ_I64(test, connect(caller, (const struct sockaddr *)&place, sizeof place), 0);
    CHECK_EQ_I64(test, fcntl(caller, F_SETFL, O_NONBLOCK), 0);
    return caller;
}

int32_t kit_accept(ctest_t *test) {
    int32_t taken;
    kit_turns(test);
    taken = accept(kit.head, NULL, NULL);
    CHECK(test, taken >= 0);
    CHECK_EQ_I64(test, fcntl(taken, F_SETFL, O_NONBLOCK), 0);
    return taken;
}

uint32_t kit_give(int32_t into, const char *bytes, uint32_t len) {
    ssize_t count = send(into, bytes, len, MSG_NOSIGNAL);
    return count > 0 ? (uint32_t)count : 0;
}

uint32_t kit_take(int32_t from, char *bytes, uint32_t len) {
    uint32_t taken = 0;
    ssize_t count = 1;
    while (taken < len && count > 0) {
        count = recv(from, bytes + taken, len - taken, 0);
        taken += count > 0 ? (uint32_t)count : 0;
    }
    return taken;
}

bool kit_ended(int32_t from) {
    char byte;
    return recv(from, &byte, 1, 0) == 0;
}

bool kit_logged(const char *text) {
    size_t len;
    (void)fflush(kit.wire.log);
    rewind(kit.wire.log);
    len = fread(kit.log, 1, sizeof kit.log - 1, kit.wire.log);
    kit.log[len] = '\0';
    return strstr(kit.log, text) != NULL;
}
