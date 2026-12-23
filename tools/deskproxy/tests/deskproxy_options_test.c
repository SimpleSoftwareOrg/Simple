#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskproxy/deskproxy.h"

enum { OPTIONS_WORDS = 10 };

static char options_text[1024];
static char *options_words[OPTIONS_WORDS];
static deskproxy_options options_seen;

static bool options_take(const char *line) {
    int32_t count = 1;
    options_words[0] = options_text;
    strcpy(options_text, line);
    for (size_t index = 0; options_text[index] != '\0' && count < OPTIONS_WORDS; index++) {
        if (options_text[index] == ' ') {
            options_text[index] = '\0';
            options_words[count] = options_text + index + 1u;
            count++;
        }
    }
    return deskproxy_options_read(count, options_words, &options_seen);
}

static void options_two_files(ctest_t *test) {
    CHECK(test, options_take("deskproxy --log /run/log --hosts /run/hosts"));
    CHECK_EQ_STR(test, options_seen.hosts_path, "/run/hosts");
    CHECK_EQ_STR(test, options_seen.log_path, "/run/log");
    CHECK(test, options_seen.test_name == NULL);
    CHECK(test, options_seen.test_path == NULL);
}

static void options_test_host(ctest_t *test) {
    CHECK(test, options_take("deskproxy --hosts /h --log /l --test-host form.test.example /run/site"));
    CHECK_EQ_STR(test, options_seen.test_name, "form.test.example");
    CHECK_EQ_STR(test, options_seen.test_path, "/run/site");
}

static void options_test_host_name(ctest_t *test) {
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host shop.example /run/site"));
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host test.example /run/site"));
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host .test.example /run/site"));
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host xtest.example /run/site"));
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host a.test.example.evil.example /run/site"));
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host *.test.example /run/site"));
    CHECK(test, !options_take("deskproxy --hosts /h --log /l --test-host Form.test.example /run/site"));
}

static void options_wrong_use(ctest_t *test) {
    static const char *const bad[] = {
        "deskproxy", "deskproxy --hosts /h", "deskproxy --log /l", "deskproxy --hosts /h --log",
        "deskproxy --hosts h --log /l", "deskproxy --hosts /h --log l", "deskproxy --hosts / --log /l",
        "deskproxy --hosts /h --hosts /h --log /l", "deskproxy --hosts /h --log /l --log /l",
        "deskproxy --hosts /h --log /l --any", "deskproxy --hosts /h --log /l --any /a",
        "deskproxy --test-host a.test.example /s --hosts /h --log /l --test-host a.test.example /s",
        "deskproxy --hosts /h --log /l --test-host form.test.example",
        "deskproxy --hosts /h --log /l --test-host form.test.example site",
    };
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !options_take(bad[index]));
    }
}

static void options_socket_path_length(ctest_t *test) {
    static const char start[] = "deskproxy --hosts /h --log /l --test-host form.test.example /";
    char line[256];
    memset(line, 'a', sizeof line);
    memcpy(line, start, sizeof start - 1u);
    line[sizeof start - 1u + 106u] = '\0';
    CHECK(test, options_take(line));
    CHECK_EQ_U64(test, strlen(options_seen.test_path), 107u);
    line[sizeof start - 1u + 106u] = 'a';
    line[sizeof start - 1u + 107u] = '\0';
    CHECK(test, !options_take(line));
}

CTEST_SUITE("deskproxy_options", {"two_files", options_two_files}, {"test_host", options_test_host},
            {"test_host_name", options_test_host_name}, {"wrong_use", options_wrong_use},
            {"socket_path_length", options_socket_path_length})
