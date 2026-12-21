#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/hookserve/tests/fixture.h"

static void hookserve_init_test_refused(ctest_t *test, const hookserve_config *config) {
    CHECK(test, !hookserve_init(&fixture_driver, config));
}

static void hookserve_init_test_arguments_and_kinds(ctest_t *test) {
    hookserve_config config = hookserve_test_config();
    CHECK(test, !hookserve_init(NULL, &config));
    CHECK(test, !hookserve_init(&fixture_driver, NULL));
    CHECK(test, hookserve_init(&fixture_driver, &config));
    config = hookserve_test_config();
    config.system = EV_MAX_SYSTEMS;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.received_kind = config.blob_kind;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.blob_kind = EV_KIND_STARTED;
    hookserve_init_test_refused(test, &config);
}

static void hookserve_init_test_names_and_ports(ctest_t *test) {
    hookserve_config config = hookserve_test_config();
    config.page_secret_name = (core_str_t){NULL, 0};
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.page_token_name = (core_str_t){NULL, 0};
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.instagram_secret_name.len = 0;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.instagram_token_name.len = 4097;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.mono.ops = NULL;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.wall.ops = NULL;
    hookserve_init_test_refused(test, &config);
}

static void hookserve_init_test_stores_and_paths(ctest_t *test) {
    static const uint8_t relative_path[] = "relative";
    hookserve_config config = hookserve_test_config();
    config.host = NULL;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.listener = NULL;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.secret_store = NULL;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.blob_store = NULL;
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.hooks.page_path = (hooks_bytes_t){NULL, 0};
    hookserve_init_test_refused(test, &config);
    config = hookserve_test_config();
    config.hooks.instagram_path = (hooks_bytes_t){relative_path, sizeof relative_path - 1u};
    hookserve_init_test_refused(test, &config);
    CHECK(test, !hookserve_listen(NULL, &(uint16_t){0}));
}


static void hookserve_init_test_start_succeeds(ctest_t *test) {
    CHECK(test, hookserve_test_start());
}


typedef struct hookserve_init_limit_expect_t {
    uint64_t got;
    uint64_t want;
} hookserve_init_limit_expect_t;

static void hookserve_init_test_limits_pinned(ctest_t *test) {
    static const hookserve_init_limit_expect_t limits[] = {
        {HOOKSERVE_CONNECTIONS, 4}, {HOOKSERVE_PRODUCTS, 2}, {HOOKSERVE_LIMIT_BODIES, 60},
        {HOOKSERVE_LIMIT_WINDOW_MS, 60000}, {HOOKSERVE_HEAD_MS, 10000}, {HOOKSERVE_BODY_MS, 10000},
        {HOOKSERVE_REQUEST_MS, 30000}, {HOOKSERVE_SEND_MS, 10000}, {HOOKSERVE_QUEUE_MS, 30000},
        {HOOKSERVE_LISTEN_MS, 50}, {HOOKSERVE_POLL_MS, 10}, {HOOKSERVE_ANSWER_BYTES, 512},
    };
    for (size_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
        CHECK_EQ_U64(test, limits[index].got, limits[index].want);
    }
}

CTEST_SUITE("hookserve_init",
            {"hookserve_init_start_succeeds", hookserve_init_test_start_succeeds},
            {"hookserve_init_limits_pinned", hookserve_init_test_limits_pinned},
            {"hookserve_init_arguments_and_kinds", hookserve_init_test_arguments_and_kinds},
            {"hookserve_init_names_and_ports", hookserve_init_test_names_and_ports},
            {"hookserve_init_stores_and_paths", hookserve_init_test_stores_and_paths})
