#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <resolv.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/src/look_up.h"

enum { ONE_SECOND_MS = 1000, SOON_MS = 2500, LONG_MS = PNET_SHORT_MS };

static uint64_t now(void) { return pnet_sys_libc.now_ms(NULL); }

static int silent_server(void) {
    struct sockaddr_in here = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t length = sizeof here;
    const int server = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (server < 0 || bind(server, (const struct sockaddr *)&here, sizeof here) != 0) return -1;
    if (getsockname(server, (struct sockaddr *)&here, &length) != 0 || res_init() != 0) return -1;
    _res.nsaddr_list[0] = here;
    _res.nscount = 1;
    return server;
}

static bool was_asked(int server) {
    struct pollfd asked = {.fd = server, .events = POLLIN};
    return poll(&asked, 1, 0) == 1;
}

static void t_a_silent_name_server_holds_a_connect_for_its_time_only(ctest_t *test) {
    static pnet_t connection;
    const int server = silent_server();
    const int seconds = _res.retrans;
    const int rounds = _res.retry;
    const uint64_t begun = now();
    CHECK(test, server >= 0 && pnet_init_real(&connection));
    CHECK(test, pnet_connect(&connection, core_str_from_cstr("nobody.example"), 1, begun + ONE_SECOND_MS) != PNET_OK);
    CHECK(test, now() - begun < SOON_MS);
    CHECK(test, was_asked(server));
    CHECK(test, _res.retrans == seconds && _res.retry == rounds);
    CHECK_EQ_I64(test, close(server), 0);
}

static void t_a_search_line_does_not_make_it_longer(ctest_t *test) {
    static pnet_t connection;
    static char domain[] = "one.example";
    const int server = silent_server();
    const uint64_t begun = now();
    _res.dnsrch[0] = domain;
    _res.dnsrch[1] = NULL;
    _res.retrans = 1;
    _res.retry = 1;
    CHECK(test, server >= 0 && pnet_init_real(&connection));
    CHECK(test, pnet_connect(&connection, core_str_from_cstr("nobody.example"), 1, begun + ONE_SECOND_MS) != PNET_OK);
    CHECK(test, now() - begun < SOON_MS - ONE_SECOND_MS / 2);
    CHECK_EQ_I64(test, close(server), 0);
}

static void t_an_ipv6_literal_is_no_name(ctest_t *test) {
    pnet_addr_t found[1];
    size_t count = 0;
    pnet_look_up_most(ONE_SECOND_MS);
    CHECK(test, pnet_sys_libc.resolve(NULL, "::1", (pnet_addr_buf_t){found, 1}, &count) == 0 && count == 1 && found[0].family == PNET_V6);
    pnet_look_up_most(UINT64_MAX);
}

static void t_a_look_up_with_time_keeps_the_times_of_the_system(ctest_t *test) {
    pnet_look_up_times before;
    CHECK_EQ_I64(test, res_init(), 0);
    const int seconds = _res.retrans;
    const int rounds = _res.retry;
    pnet_look_up_most(LONG_MS);
    pnet_look_up_begins(&before);
    CHECK(test, _res.retrans == seconds && _res.retry == rounds);
    pnet_look_up_ends(&before);
    pnet_look_up_most(ONE_SECOND_MS);
    pnet_look_up_begins(&before);
    CHECK(test, _res.retrans == 1 && _res.retry == 1 && (_res.options & (RES_DNSRCH | RES_DEFNAMES)) == 0);
    pnet_look_up_ends(&before);
    CHECK(test, _res.retrans == seconds && _res.retry == rounds);
}

CTEST_SUITE("look_up", {"a_search_line_does_not_make_it_longer", t_a_search_line_does_not_make_it_longer},
            {"an_ipv6_literal_is_no_name", t_an_ipv6_literal_is_no_name},
            {"a_silent_name_server_holds_a_connect_for_its_time_only", t_a_silent_name_server_holds_a_connect_for_its_time_only},
            {"a_look_up_with_time_keeps_the_times_of_the_system", t_a_look_up_with_time_keeps_the_times_of_the_system})
