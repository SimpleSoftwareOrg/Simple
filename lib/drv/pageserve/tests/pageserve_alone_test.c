#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { ALONE_TARGET = 64 };

static const char ALONE_LINE[] = "Cross-Origin-Embedder-Policy: require-corp\r\n";
static const char KEPT_LINE[] = "Cache-Control: private, max-age=31536000, immutable\r\n";
static const char ALONE_SHELL[] = "<!doctype html><meta http-equiv=\"Cross-Origin-Embedder-Policy\" content=\"require-corp\">"
                                  "<script type=module src=/app/000000000000/club.js></script>";
static const char OTHER_SHELL[] = "<!doctype html><meta http-equiv=\"Cross-Origin-Embedder-Policy\" content=\"unsafe-none\">"
                                  "<script type=module src=/app/000000000000/club.js></script>";
static const char PLAIN_MARK[] = "bfd2632829b8";

static bool alone_start(const char *shell) {
    return pageserve_kit_start_shell((pageserve_text){.bytes = (const unsigned char *)shell, .len = strlen(shell)});
}

static pageserve_kit_client *alone_open(const char *target) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    pageserve_kit_client *client = pageserve_kit_send(&ask);
    pageserve_kit_turns(2);
    return client;
}

static pageserve_kit_client *alone_open_script(const char *mark) {
    static char target[ALONE_TARGET];
    core_buf_t line;
    if (!core_buf_init(&line, target, sizeof target)) return NULL;
    core_buf_put_str(&line, core_str_from_cstr("/app/"));
    core_buf_put_str(&line, (core_str_t){.ptr = mark, .len = PAGESERVE_MARK_SIGNS});
    core_buf_put_str(&line, core_str_from_cstr("/club.js"));
    return alone_open(core_buf_cstr(&line));
}

static void pageserve_a_shell_that_wishes_it_stands_alone(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, alone_start(ALONE_SHELL));
    client = alone_open("/nights");
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_says(client, ALONE_LINE));
    CHECK(test, pageserve_kit_says(client, "Cross-Origin-Opener-Policy: same-origin\r\n"));
    client = alone_open("/app/in");
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, !pageserve_kit_says(client, ALONE_LINE));
}

static void pageserve_any_other_shell_stays_as_it_was(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK(test, !pageserve_kit_says(alone_open("/"), ALONE_LINE));
    CHECK(test, alone_start(OTHER_SHELL));
    CHECK(test, !pageserve_kit_says(alone_open("/"), ALONE_LINE));
    CHECK_EQ_MEM(test, pageserve_kit_driver.mark, PAGESERVE_MARK_SIGNS, PLAIN_MARK, strlen(PLAIN_MARK));
}

static void pageserve_every_file_may_be_a_worker_of_such_a_page(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK(test, pageserve_kit_says(alone_open_script(PLAIN_MARK), ALONE_LINE));
    CHECK(test, alone_start(ALONE_SHELL));
    CHECK(test, pageserve_kit_says(alone_open_script(pageserve_kit_driver.mark), ALONE_LINE));
    CHECK(test, pageserve_kit_says(alone_open_script(PLAIN_MARK), ALONE_LINE));
}

static void pageserve_no_file_kept_from_before_is_asked_by_such_a_page(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, alone_start(ALONE_SHELL));
    CHECK(test, memcmp(pageserve_kit_driver.mark, PLAIN_MARK, PAGESERVE_MARK_SIGNS) != 0);
    CHECK(test, !pageserve_kit_says(alone_open("/"), PLAIN_MARK));
    client = alone_open_script(pageserve_kit_driver.mark);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_says(client, KEPT_LINE));
    client = alone_open_script(PLAIN_MARK);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, !pageserve_kit_says(client, KEPT_LINE));
}

CTEST_SUITE("pageserve_alone", {"a_shell_that_wishes_it_stands_alone", pageserve_a_shell_that_wishes_it_stands_alone},
            {"any_other_shell_stays_as_it_was", pageserve_any_other_shell_stays_as_it_was},
            {"every_file_may_be_a_worker_of_such_a_page", pageserve_every_file_may_be_a_worker_of_such_a_page},
            {"no_file_kept_from_before_is_asked_by_such_a_page", pageserve_no_file_kept_from_before_is_asked_by_such_a_page})
