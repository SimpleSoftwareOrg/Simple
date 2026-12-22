#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char FIRST[] = "alpha-first-value-0123456789";
static const char SECOND[] = "alpha-second-value-987654321";

static void keyserve_a_token_ends_sixty_seconds_after_its_time(ctest_t *test) {
    keyserve_kit_ask list = keyserve_kit_get("/keys/list");
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", FIRST);
    CHECK(test, keyserve_kit_start());
    keyserve_kit_wait(3459000);
    CHECK_EQ_U64(test, keyserve_kit_told(&list), 200);
    keyserve_kit_wait(1000);
    CHECK_EQ_U64(test, keyserve_kit_told(&list), 401);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 401);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
}

static void keyserve_a_bent_signature_is_no_token(ctest_t *test) {
    static char bent[KEYSERVE_KIT_GIVEN];
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", FIRST);
    size_t len = strlen(keyserve_kit_owner_token);
    CHECK(test, keyserve_kit_start() && len < sizeof bent);
    memcpy(bent, keyserve_kit_owner_token, len + 1u);
    bent[len - 20u] = bent[len - 20u] == 'A' ? 'B' : 'A';
    ask.token = bent;
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 401);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
}

static void keyserve_strangers_that_stay_open_do_not_hold_a_place(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", FIRST);
    keyserve_kit_client *strangers[12];
    const keyserve_kit_client *owner;
    CHECK(test, keyserve_kit_start());
    ask.token = "x";
    for (size_t index = 0; index < 12; index++) {
        strangers[index] = keyserve_kit_send(&ask);
        CHECK(test, strangers[index] != NULL);
        if (index % 2 == 1) strangers[index]->window = 0;
    }
    ask.token = keyserve_kit_owner_token;
    owner = keyserve_kit_send(&ask);
    CHECK(test, keyserve_kit_settle(4));
    CHECK_EQ_U64(test, keyserve_kit_status(owner), 200);
    for (size_t index = 0; index < 12; index++) {
        CHECK(test, strangers[index]->closed);
        CHECK_EQ_U64(test, keyserve_kit_status(strangers[index]), index % 2 == 1 ? 0 : 401);
    }
    CHECK_EQ_U64(test, keyserve_kit_leaks(SECOND), 0);
}

static void keyserve_check_closed_at_once(ctest_t *test, const keyserve_kit_client *client, uint32_t status) {
    CHECK(test, client != NULL && keyserve_kit_settle(1));
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, keyserve_kit_status(client), status);
    CHECK_EQ_U64(test, keyserve_kit_leaks(FIRST), 0);
    CHECK(test, keyserve_kit_slots_clean());
}

static void keyserve_every_refusal_without_an_owner_is_closed_at_once(ctest_t *test) {
    static char wide[8300];
    static const char broken[] = "BROKEN\r\n\r\n";
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", FIRST);
    memset(wide, 'q', sizeof wide);
    CHECK(test, keyserve_kit_start());
    keyserve_check_closed_at_once(test, keyserve_kit_connect(broken, sizeof broken - 1u), 400);
    keyserve_check_closed_at_once(test, keyserve_kit_connect(wide, sizeof wide), 431);
    ask.token = NULL;
    keyserve_check_closed_at_once(test, keyserve_kit_send(&ask), 401);
    ask.token = keyserve_kit_guest_token;
    keyserve_check_closed_at_once(test, keyserve_kit_send(&ask), 403);
}

static void keyserve_refusals_before_the_body_count_for_that_person_only(ctest_t *test) {
    static const char *const targets[] = {"/keys/1/9", "/keys/33/0", "/keys/1/0/back"};
    static const uint32_t statuses[] = {409, 404, 405};
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", NULL);
    CHECK(test, keyserve_kit_start());
    ask.length = "28";
    for (uint32_t round = 0; round < 30; round++) {
        ask.target = targets[round % 3u];
        CHECK_EQ_U64(test, keyserve_kit_told(&ask), statuses[round % 3u]);
    }
    ask = keyserve_kit_put("/keys/1/0", FIRST);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 429);
    ask.token = keyserve_kit_second_token;
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_foreign_pages_do_not_lock_an_owner_out(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_post("/keys/1/0/remove");
    CHECK(test, keyserve_kit_start());
    ask.origin = "https://media.example.com";
    ask.fetch_site = "cross-site";
    for (uint32_t round = 0; round < 31; round++) CHECK_EQ_U64(test, keyserve_kit_told(&ask), 403);
    ask = keyserve_kit_put("/keys/1/0", FIRST);
    CHECK_EQ_U64(test, keyserve_kit_told(&ask), 200);
}

static void keyserve_a_second_request_on_one_connection_is_never_read(ctest_t *test) {
    static char both[KEYSERVE_KIT_GIVEN];
    keyserve_kit_ask ask = keyserve_kit_get("/keys/list");
    const keyserve_kit_client *client;
    size_t len;
    CHECK(test, keyserve_kit_start());
    len = keyserve_kit_write_ask(&ask, both, sizeof both);
    ask = keyserve_kit_put("/keys/1/0", SECOND);
    ask.token = keyserve_kit_second_token;
    len += keyserve_kit_write_ask(&ask, both + len, sizeof both - len);
    client = keyserve_kit_connect(both, len);
    CHECK(test, client != NULL && keyserve_kit_settle(3));
    CHECK(test, client->closed && keyserve_kit_status(client) == 200);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 0);
    CHECK_EQ_U64(test, keyserve_kit_leaks(SECOND), 0);
}

CTEST_SUITE("keyserve_stranger", {"a_token_ends_sixty_seconds_after_its_time", keyserve_a_token_ends_sixty_seconds_after_its_time},
            {"a_bent_signature_is_no_token", keyserve_a_bent_signature_is_no_token},
            {"strangers_that_stay_open_do_not_hold_a_place", keyserve_strangers_that_stay_open_do_not_hold_a_place},
            {"every_refusal_without_an_owner_is_closed_at_once", keyserve_every_refusal_without_an_owner_is_closed_at_once},
            {"refusals_before_the_body_count_for_that_person_only", keyserve_refusals_before_the_body_count_for_that_person_only},
            {"foreign_pages_do_not_lock_an_owner_out", keyserve_foreign_pages_do_not_lock_an_owner_out},
            {"a_second_request_on_one_connection_is_never_read", keyserve_a_second_request_on_one_connection_is_never_read})
