#include <string.h>

#include "apps/factory/relay/tests/factory_relay_kit.h"
#include "ctest/ctest.h"

static bool opt_call(int32_t count, char **args, factory_relay_options *out) {
    return factory_relay_parse(count, args, out);
}

static void opt_valid_limits(ctest_t *test) {
    static char path_max[108];
    memset(path_max, 'a', 107u);
    path_max[0] = '/';
    path_max[107] = '\0';
    char *min_args[] = {"factory-relay", "--port", "1", "--socket", "/"};
    char *mid_args[] = {"factory-relay", "--port", "3128", "--socket", "/run/relay.sock"};
    char *max_args[] = {"factory-relay", "--port", "65535", "--socket", path_max};
    factory_relay_options parsed = {0u, NULL};
    CHECK(test, opt_call(5, min_args, &parsed));
    CHECK_EQ_U64(test, parsed.port, 1u);
    CHECK_EQ_STR(test, parsed.socket_path, "/");
    CHECK(test, opt_call(5, mid_args, &parsed));
    CHECK_EQ_U64(test, parsed.port, 3128u);
    CHECK_EQ_STR(test, parsed.socket_path, "/run/relay.sock");
    CHECK(test, opt_call(5, max_args, &parsed));
    CHECK_EQ_U64(test, parsed.port, 65535u);
    CHECK_EQ_STR(test, parsed.socket_path, path_max);
}

static void opt_bad_ports(ctest_t *test) {
    static const char *const bad_ports[] = {
        "0", "01", "080", "03128", "65536", "99999", "100000", "", "+80", "-1", "80a", " 80", "80 "
    };
    factory_relay_options parsed = {99u, "keep"};
    for (size_t index = 0u; index < sizeof bad_ports / sizeof bad_ports[0]; index++) {
        char word[16];
        strcpy(word, bad_ports[index]);
        char *args[] = {"factory-relay", "--port", word, "--socket", "/run/a.sock"};
        CHECK(test, !opt_call(5, args, &parsed));
    }
    CHECK_EQ_U64(test, parsed.port, 99u);
    CHECK_EQ_STR(test, parsed.socket_path, "keep");
}

static void opt_bad_paths(ctest_t *test) {
    static char too_long[109];
    memset(too_long, 'b', 108u);
    too_long[0] = '/';
    too_long[108] = '\0';
    char *long_args[] = {"factory-relay", "--port", "3128", "--socket", too_long};
    char *rel_args[] = {"factory-relay", "--port", "3128", "--socket", "run/a.sock"};
    char *dot_args[] = {"factory-relay", "--port", "3128", "--socket", "./a.sock"};
    char *empty_args[] = {"factory-relay", "--port", "3128", "--socket", ""};
    factory_relay_options parsed = {0u, NULL};
    CHECK(test, !opt_call(5, long_args, &parsed));
    CHECK(test, !opt_call(5, rel_args, &parsed));
    CHECK(test, !opt_call(5, dot_args, &parsed));
    CHECK(test, !opt_call(5, empty_args, &parsed));
}

static void opt_bad_count(ctest_t *test) {
    char *extra[] = {"factory-relay", "--port", "3128", "--socket", "/a", "more"};
    char *short_args[] = {"factory-relay", "--port", "3128", "--socket"};
    factory_relay_options parsed = {0u, NULL};
    CHECK(test, !opt_call(0, NULL, &parsed));
    CHECK(test, !opt_call(1, short_args, &parsed));
    CHECK(test, !opt_call(2, short_args, &parsed));
    CHECK(test, !opt_call(3, short_args, &parsed));
    CHECK(test, !opt_call(4, short_args, &parsed));
    CHECK(test, !opt_call(6, extra, &parsed));
}

static void opt_bad_flags(ctest_t *test) {
    char *swapped[] = {"factory-relay", "--socket", "/a", "--port", "3128"};
    char *wrong_first[] = {"factory-relay", "--listen", "3128", "--socket", "/a"};
    char *wrong_second[] = {"factory-relay", "--port", "3128", "--path", "/a"};
    factory_relay_options parsed = {0u, NULL};
    CHECK(test, !opt_call(5, swapped, &parsed));
    CHECK(test, !opt_call(5, wrong_first, &parsed));
    CHECK(test, !opt_call(5, wrong_second, &parsed));
    CHECK(test, !opt_call(5, swapped, NULL));
}

static void opt_run_usage_exit(ctest_t *test) {
    factory_relay_kit_state *state = factory_relay_kit_reset();
    char *args[] = {"factory-relay", "--port", "0", "--socket", "/run/test.sock"};
    CHECK_EQ_I64(test, factory_relay_run(&state->world, 5, args), 64);
    CHECK_EQ_U64(test, state->trace_len, 0u);
    CHECK_EQ_U64(test, state->fork_calls, 0u);
    CHECK(test, state->stderr_len > 0u);
    CHECK(test, strchr(state->stderr_buf, '\n') == state->stderr_buf + state->stderr_len - 1u);
}

CTEST_SUITE("factory_relay_options",
            {"valid_limits", opt_valid_limits},
            {"bad_ports", opt_bad_ports},
            {"bad_paths", opt_bad_paths},
            {"bad_count", opt_bad_count},
            {"bad_flags", opt_bad_flags},
            {"run_usage_exit", opt_run_usage_exit})
