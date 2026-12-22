#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/keyserve/tests/keyserve_kit.h"

static const char FIRST[] = "alpha-first-value-0123456789";
static const char SECOND[] = "alpha-second-value-987654321";

static uint32_t keyserve_ask_put(const char *target, const char *value) {
    keyserve_kit_ask ask = keyserve_kit_put(target, value);
    return keyserve_kit_told(&ask);
}

static uint32_t keyserve_ask_post(const char *target) {
    keyserve_kit_ask ask = keyserve_kit_post(target);
    return keyserve_kit_told(&ask);
}

static void keyserve_check_event(ctest_t *test, const keyserve_kit_changed *wanted) {
    const keyserve_kit_changed *seen;
    static const uint8_t none[KEYBOOK_FINGERPRINT_BYTES] = {0};
    CHECK(test, keyserve_kit_book.count > 0 && keyserve_kit_book.count <= KEYSERVE_KIT_SEEN);
    if (keyserve_kit_book.count == 0 || keyserve_kit_book.count > KEYSERVE_KIT_SEEN) return;
    seen = &keyserve_kit_book.seen[keyserve_kit_book.count - 1u];
    CHECK_EQ_U64(test, seen->number, wanted->number);
    CHECK_EQ_U64(test, seen->action, wanted->action);
    CHECK_EQ_U64(test, seen->change, wanted->change);
    CHECK_EQ_U64(test, seen->person, wanted->person);
    CHECK_EQ_U64(test, seen->is_set, wanted->is_set);
    CHECK_EQ_U64(test, seen->has_previous, wanted->has_previous);
    CHECK_EQ_U64(test, (uint64_t)seen->at_utc, KEYSERVE_KIT_NOW);
    CHECK(test, (memcmp(seen->fingerprint, none, sizeof none) != 0) == (wanted->is_set != 0));
}

static void keyserve_a_key_is_set_replaced_brought_back_and_removed(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/2/0", FIRST), 200);
    CHECK(test, keyserve_kit_holds(2, FIRST));
    keyserve_check_event(test, &(keyserve_kit_changed){.number = 2, .action = 1, .change = 1, .person = 6, .is_set = 1});
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/2/1", SECOND), 200);
    CHECK(test, keyserve_kit_holds(2, SECOND));
    keyserve_check_event(test, &(keyserve_kit_changed){.number = 2, .action = 1, .change = 2, .person = 6, .is_set = 1, .has_previous = 1});
    CHECK_EQ_U64(test, keyserve_ask_post("/keys/2/2/back"), 200);
    CHECK(test, keyserve_kit_holds(2, FIRST));
    keyserve_check_event(test, &(keyserve_kit_changed){.number = 2, .action = 2, .change = 3, .person = 6, .is_set = 1, .has_previous = 1});
    CHECK_EQ_U64(test, keyserve_ask_post("/keys/2/3/remove"), 200);
    CHECK_EQ_U64(test, keyserve_kit_value(2).len, 0);
    keyserve_check_event(test, &(keyserve_kit_changed){.number = 2, .action = 3, .change = 4, .person = 6});
    CHECK_EQ_U64(test, keyserve_kit_book.count, 4);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/2/4", SECOND), 200);
    CHECK_EQ_U64(test, keyserve_kit_change(2), 5);
}

static void keyserve_the_answer_is_the_new_row(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/5/0", "a-hook-secret");
    const keyserve_kit_client *client;
    CHECK(test, keyserve_kit_start());
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(2));
    CHECK_EQ_U64(test, keyserve_kit_status(client), 200);
    CHECK(test, core_str_starts_with(keyserve_kit_body(client), core_str_from_cstr("{\"number\":5,\"service\":\"Hooks\",")));
    CHECK(test, keyserve_kit_says(client, "\"set\":true,\"removed\":false,\"you\":true,\"at\":1765000200,\"change\":1,"));
    ask = keyserve_kit_post("/keys/5/1/remove");
    client = keyserve_kit_send(&ask);
    CHECK(test, client != NULL && keyserve_kit_settle(2));
    CHECK(test, keyserve_kit_says(client, "\"set\":false,\"removed\":true,\"you\":true,\"at\":1765000200,\"change\":2,\"fingerprint\":\"\","));
}

static void keyserve_a_replayed_set_never_brings_an_older_value(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", FIRST), 200);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/1", SECOND), 200);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", FIRST), 409);
    CHECK(test, keyserve_kit_holds(1, SECOND));
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", FIRST), 409);
    CHECK(test, keyserve_kit_holds(1, SECOND));
    CHECK_EQ_U64(test, keyserve_ask_post("/keys/1/2/remove"), 200);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", FIRST), 409);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/1", SECOND), 409);
    CHECK(test, keyserve_kit_restart());
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", FIRST), 409);
    CHECK_EQ_U64(test, keyserve_kit_value(1).len, 0);
}

static void keyserve_back_with_one_number_acts_once(ctest_t *test) {
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", FIRST), 200);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/1", SECOND), 200);
    CHECK_EQ_U64(test, keyserve_ask_post("/keys/1/2/back"), 200);
    CHECK_EQ_U64(test, keyserve_ask_post("/keys/1/2/back"), 409);
    CHECK(test, keyserve_kit_holds(1, FIRST));
    CHECK_EQ_U64(test, keyserve_kit_change(1), 3);
    CHECK_EQ_U64(test, keyserve_kit_book.count, 3);
}

static void keyserve_of_two_requests_with_one_number_the_first_whole_one_wins(ctest_t *test) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", FIRST);
    keyserve_kit_client *early;
    keyserve_kit_client *late;
    ask.length = "28";
    ask.body = NULL;
    CHECK(test, keyserve_kit_start());
    early = keyserve_kit_send(&ask);
    late = keyserve_kit_send(&ask);
    CHECK(test, keyserve_kit_settle(2) && early != NULL && late != NULL);
    CHECK_EQ_U64(test, keyserve_kit_status(early) + keyserve_kit_status(late), 0);
    CHECK(test, keyserve_kit_feed(late, SECOND, sizeof SECOND - 1u) && keyserve_kit_feed(early, FIRST, sizeof FIRST - 1u));
    keyserve_kit_turn();
    CHECK_EQ_U64(test, keyserve_kit_status(early) + keyserve_kit_status(late), 609);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 1);
    CHECK(test, keyserve_kit_holds(1, keyserve_kit_status(early) == 200 ? FIRST : SECOND));
    CHECK(test, keyserve_kit_settle(1));
    CHECK_EQ_U64(test, keyserve_kit_book.count, 1);
}

static void keyserve_a_value_may_be_one_to_1024_signs(ctest_t *test) {
    static char value[1026];
    memset(value, 'k', 1025);
    CHECK(test, keyserve_kit_start());
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", value), 413);
    value[1024] = 0;
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/0", value), 200);
    CHECK_EQ_U64(test, keyserve_kit_value(1).len, 1024);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/1", ""), 400);
    CHECK_EQ_U64(test, keyserve_ask_put("/keys/1/1", "k"), 422);
    CHECK_EQ_U64(test, keyserve_kit_change(1), 1);
}

CTEST_SUITE("keyserve_change",
            {"a_key_is_set_replaced_brought_back_and_removed", keyserve_a_key_is_set_replaced_brought_back_and_removed},
            {"the_answer_is_the_new_row", keyserve_the_answer_is_the_new_row},
            {"a_replayed_set_never_brings_an_older_value", keyserve_a_replayed_set_never_brings_an_older_value},
            {"back_with_one_number_acts_once", keyserve_back_with_one_number_acts_once},
            {"of_two_requests_with_one_number_the_first_whole_one_wins",
             keyserve_of_two_requests_with_one_number_the_first_whole_one_wins},
            {"a_value_may_be_one_to_1024_signs", keyserve_a_value_may_be_one_to_1024_signs})
