#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

static const char KEPT_LINE[] = "Cache-Control: private, max-age=31536000, immutable\r\n";
static const char NOT_KEPT_LINE[] = "Cache-Control: no-store\r\n";

static pageserve_kit_client *pageserve_files_open(const char *target) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    pageserve_kit_client *client = pageserve_kit_send(&ask);
    pageserve_kit_turns(2);
    return client;
}

static void pageserve_a_file_under_the_present_mark_is_kept(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_files_open("/app/bfd2632829b8/club.css");
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, "body{margin:0}"));
    CHECK(test, pageserve_kit_says(client, KEPT_LINE));
    CHECK(test, pageserve_kit_says(client, "Content-Type: text/css; charset=utf-8\r\n"));
}

static void pageserve_an_old_mark_gives_the_present_file_unkept(ctest_t *test) {
    pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    client = pageserve_files_open("/app/0123456789ab/club.js");
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, pageserve_kit_body_is(client, "export const club = 1;"));
    CHECK(test, pageserve_kit_says(client, NOT_KEPT_LINE));
    CHECK(test, !pageserve_kit_says(client, "immutable"));
}

static void pageserve_an_unknown_file_is_not_found(ctest_t *test) {
    static const char *const targets[] = {
        "/app/bfd2632829b8/club.jsx", "/app/bfd2632829b8/club.j", "/app/bfd2632829b8/", "/app/bfd2632829b8",
        "/app/bfd2632829b8/club.js?1", "/app/bfd2632829b8//club.js", "/app/bfd2632829b/club.js", "/app/bfd2632829b80/club.js",
        "/app/BFD2632829B8/club.js", "/app/gfd2632829b8/club.js", "/app/club.js"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, pageserve_kit_told_target(targets[index]), 404);
    }
}

CTEST_SUITE("pageserve_files", {"a_file_under_the_present_mark_is_kept", pageserve_a_file_under_the_present_mark_is_kept},
            {"an_old_mark_gives_the_present_file_unkept", pageserve_an_old_mark_gives_the_present_file_unkept},
            {"an_unknown_file_is_not_found", pageserve_an_unknown_file_is_not_found})
