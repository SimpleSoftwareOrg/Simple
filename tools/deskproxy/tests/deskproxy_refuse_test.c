#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/tests/deskproxy_kit.h"

typedef struct refuse_case {
    const char *hosts;
    const char *request;
    const char *line;
    deskproxy_verdict verdict;
} refuse_case;

static const refuse_case refuse_cases[] = {
    {"shop.example\n", "CONNECT other.example:443 HTTP/1.1\r\n\r\n",
     "1970-01-01T00:00:00Z other.example 443 refused not-listed\n", DESKPROXY_NOT_LISTED},
    {"*.shop.example\n", "CONNECT shop.example:443 HTTP/1.1\r\n\r\n",
     "1970-01-01T00:00:00Z shop.example 443 refused not-listed\n", DESKPROXY_NOT_LISTED},
    {"shop.example\n", "CONNECT shop.example:80 HTTP/1.1\r\n\r\n", "1970-01-01T00:00:00Z shop.example 80 refused port\n",
     DESKPROXY_WRONG_PORT},
    {"shop.example\n", "CONNECT shop.example:22 HTTP/1.1\r\n\r\n", "1970-01-01T00:00:00Z shop.example 22 refused port\n",
     DESKPROXY_WRONG_PORT},
    {"shop.example\n", "GET http://shop.example/secret HTTP/1.1\r\n\r\n",
     "1970-01-01T00:00:00Z shop.example 80 refused plain-http\n", DESKPROXY_PLAIN_HTTP},
    {"shop.example\n", "GET http://shop.example:443/secret HTTP/1.1\r\n\r\n",
     "1970-01-01T00:00:00Z shop.example 443 refused plain-http\n", DESKPROXY_PLAIN_HTTP},
    {"shop.example\n", "GET /secret HTTP/1.1\r\nHost: shop.example\r\n\r\n",
     "1970-01-01T00:00:00Z - - refused bad-request\n", DESKPROXY_BAD_REQUEST},
    {"shop.example\n", "CONNECT shop.example:443 HTTP/1.0\r\n\r\n", "1970-01-01T00:00:00Z - - refused bad-request\n",
     DESKPROXY_BAD_REQUEST},
    {"shop.example\n", "CONNECT SHOP.example:443 HTTP/1.1\r\n\r\n", "1970-01-01T00:00:00Z bad-name 443 refused bad-name\n",
     DESKPROXY_BAD_NAME},
    {"shop.example\n", "CONNECT 127.0.0.1:443 HTTP/1.1\r\n\r\n", "1970-01-01T00:00:00Z bad-name 443 refused bad-name\n",
     DESKPROXY_BAD_NAME},
    {"shop.example\n", "CONNECT :443 HTTP/1.1\r\n\r\n", "1970-01-01T00:00:00Z - - refused bad-name\n", DESKPROXY_BAD_NAME},
    {"shop.example\nBAD\n", "CONNECT shop.example:443 HTTP/1.1\r\n\r\n",
     "1970-01-01T00:00:00Z shop.example 443 refused bad-hosts-file\n", DESKPROXY_BAD_HOSTS},
    {"", "CONNECT shop.example:443 HTTP/1.1\r\n\r\n", "1970-01-01T00:00:00Z shop.example 443 refused bad-hosts-file\n",
     DESKPROXY_BAD_HOSTS},
};

static void refuse_before_resolving(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    for (size_t index = 0; index < sizeof refuse_cases / sizeof refuse_cases[0]; index++) {
        const refuse_case *item = &refuse_cases[index];
        deskproxy_kit_reset(item->hosts);
        deskproxy_kit_input(&world->guest, item->request);
        CHECK_EQ_I64(test, deskproxy_kit_serve(), item->verdict);
        CHECK_EQ_STR(test, world->record_line, item->line);
        CHECK(test, deskproxy_kit_refused(item->line));
        CHECK_EQ_U64(test, world->net.resolve_calls, 0u);
        CHECK_EQ_U64(test, world->net.connect_calls + world->net.local_calls, 0u);
    }
}

static void refuse_test_host_rules(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_work()->options.test_name = "form.test.example";
    deskproxy_kit_work()->options.test_path = "/site";
    deskproxy_kit_input(&world->guest, "GET http://form.test.example/ HTTP/1.1\r\n\r\n");
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NOT_LISTED);
    CHECK_EQ_U64(test, world->net.local_calls, 0u);
    (void)deskproxy_hosts_read(&deskproxy_kit_work()->hosts, core_str_from_cstr("*.test.example"));
    deskproxy_kit_input(&world->guest, "GET http://other.test.example/ HTTP/1.1\r\n\r\n");
    world->guest.input_used = 0u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_PLAIN_HTTP);
    CHECK_EQ_U64(test, world->net.local_calls, 0u);
}

static void refuse_reads_the_rest(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT other.example:443 HTTP/1.1\r\n\r\nmore from the browser");
    world->guest.take = 38u;
    world->interrupts = 2u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NOT_LISTED);
    CHECK_EQ_U64(test, world->guest.input_used, world->guest.input_length);
}

static void refuse_leaves_after_one_second(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT other.example:443 HTTP/1.1\r\n\r\n");
    world->guest.silent_after = true;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NOT_LISTED);
    CHECK_EQ_U64(test, world->now, 2000u);
}

static void refuse_leaves_a_flood(ctest_t *test) {
    static char flood[200000];
    deskproxy_kit_world *world = deskproxy_kit_state();
    memset(flood, 'a', sizeof flood - 1u);
    memcpy(flood, "CONNECT other.example:443 HTTP/1.1\r\n\r\n", 38u);
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, flood);
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NOT_LISTED);
    CHECK_EQ_U64(test, world->guest.input_used, 9u * 8192u);
}

static void refuse_to_a_gone_guest(ctest_t *test) {
    deskproxy_kit_world *world = deskproxy_kit_state();
    deskproxy_kit_reset("shop.example\n");
    deskproxy_kit_input(&world->guest, "CONNECT other.example:443 HTTP/1.1\r\n\r\n");
    world->guest.send_breaks_at = 0u;
    CHECK_EQ_I64(test, deskproxy_kit_serve(), DESKPROXY_NOT_LISTED);
    CHECK_EQ_U64(test, world->record_count, 1u);
    CHECK_EQ_U64(test, world->guest.output_used, 0u);
}

CTEST_SUITE("deskproxy_refuse", {"before_resolving", refuse_before_resolving}, {"test_host_rules", refuse_test_host_rules},
            {"reads_the_rest", refuse_reads_the_rest}, {"leaves_after_one_second", refuse_leaves_after_one_second},
            {"leaves_a_flood", refuse_leaves_a_flood}, {"to_a_gone_guest", refuse_to_a_gone_guest})
