#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

static pageline takeover_driver;
static const char HELLO_ONE[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}]}}";
static const char HELD_TWO[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"},{\"at\":\"/bar\",\"mark\":\"1\"}]}";

static bool prepare_fresh_target(void) {
    pageline_config config = pageline_kit_driver.config;
    return pageline_init(&takeover_driver, &config);
}

static bool feed_split_text(pageline_kit_client *client, const char *text, size_t first_len) {
    static unsigned char raw[PAGELINE_KIT_GIVEN];
    size_t built = pageline_kit_build_frame(1u, text, strlen(text), (pageline_kit_buf){raw, sizeof raw});
    if (built <= first_len) return false;
    return pageline_kit_feed(client, raw, first_len);
}

static bool feed_rest_text(pageline_kit_client *client, const char *text, size_t first_len) {
    static unsigned char raw[PAGELINE_KIT_GIVEN];
    size_t built = pageline_kit_build_frame(1u, text, strlen(text), (pageline_kit_buf){raw, sizeof raw});
    if (built <= first_len) return false;
    return pageline_kit_feed(client, raw + first_len, built - first_len);
}

static void t_fresh_and_partial_head_classification(ctest_t *test) {
    drv_open open;
    CHECK(test, pageline_kit_start());
    pageline_kit_driver.slots[0].phase = PAGELINE_WAIT_HEAD;
    pageline_kit_driver.slots[1].phase = PAGELINE_HEAD;
    pageline_kit_driver.head_owner = 1;
    pageline_kit_driver.head_len = 0;
    open = pageline_still_open(&pageline_kit_driver);
    CHECK_EQ_U64(test, open.fresh, 3u);
    CHECK_EQ_U64(test, open.answered, 0);
    pageline_kit_driver.head_len = 4;
    open = pageline_still_open(&pageline_kit_driver);
    CHECK_EQ_U64(test, open.fresh, 1u);
    CHECK_EQ_U64(test, open.answered, 0);
}

static void t_established_and_transient_classification(ctest_t *test) {
    drv_open open;
    CHECK(test, pageline_kit_start());
    pageline_kit_driver.slots[0].phase = PAGELINE_WAIT_GREETING;
    pageline_kit_driver.slots[1].phase = PAGELINE_OPEN;
    pageline_kit_driver.slots[2].phase = PAGELINE_UPGRADE_SEND;
    pageline_kit_driver.slots[3].phase = PAGELINE_REFUSE_SEND;
    pageline_kit_driver.slots[4].phase = PAGELINE_CLOSING;
    open = pageline_still_open(&pageline_kit_driver);
    CHECK_EQ_U64(test, open.fresh, 0);
    CHECK_EQ_U64(test, open.answered, 3u);
}

static void t_take_over_reopens_fresh_slot(ctest_t *test) {
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    pageline_kit_client *client;
    drv_open open;
    drv port;
    drv_turn turn = {0};
    CHECK(test, pageline_kit_start());
    turn.starts = evhost_starts(&pageline_kit_host);
    client = pageline_kit_send(&ask);
    CHECK(test, plis_accept(pageline_kit_driver.config.listener, &(uint32_t){0}) == PLIS_OK);
    pageline_kit_driver.slots[0].phase = PAGELINE_WAIT_HEAD;
    open = pageline_still_open(&pageline_kit_driver);
    CHECK_EQ_U64(test, open.fresh, 1u);
    CHECK(test, prepare_fresh_target());
    pageline_take_over(&takeover_driver, open);
    CHECK(test, takeover_driver.listening && takeover_driver.slots[0].phase == PAGELINE_WAIT_HEAD);
    port = pageline_driver(&takeover_driver);
    port.ops->turn(port.self, &turn);
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, pageline_kit_status(client), 101);
}

static void carry_open_slot(uint32_t index) {
    pageline_slot *dst = &takeover_driver.slots[index];
    *dst = pageline_kit_driver.slots[index];
    dst->reader.message_buf = NULL;
}

static void t_take_over_rebinds_open_slot_and_partial_frame(ctest_t *test) {
    pageline_kit_client *client;
    drv_open open;
    drv port;
    drv_turn turn = {0};
    CHECK(test, pageline_kit_start());
    turn.starts = evhost_starts(&pageline_kit_host);
    client = pageline_kit_greet("page01", HELLO_ONE);
    CHECK(test, client != NULL && pageline_kit_status(client) == 101);
    CHECK(test, feed_split_text(client, HELD_TWO, 10));
    pageline_kit_turns(1);
    open = pageline_still_open(&pageline_kit_driver);
    CHECK_EQ_U64(test, open.answered, 1u);
    CHECK(test, prepare_fresh_target());
    carry_open_slot(0);
    pageline_take_over(&takeover_driver, open);
    CHECK(test, takeover_driver.slots[0].reader.message_buf == takeover_driver.slots[0].in_buf);
    CHECK_EQ_U64(test, takeover_driver.slots[0].rights_due_ms, 0);
    CHECK(test, takeover_driver.next_order >= takeover_driver.slots[0].record.order);
    CHECK(test, feed_rest_text(client, HELD_TWO, 10));
    port = pageline_driver(&takeover_driver);
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, takeover_driver.slots[0].record.page_count, 2);
}

static void t_take_over_closes_unparked_answered_slot_with_1001(ctest_t *test) {
    pageline_kit_client *client;
    drv_open open;
    drv port;
    drv_turn turn = {0};
    CHECK(test, pageline_kit_start());
    turn.starts = evhost_starts(&pageline_kit_host);
    client = pageline_kit_greet("page01", HELLO_ONE);
    CHECK(test, client != NULL && pageline_kit_status(client) == 101);
    open = pageline_still_open(&pageline_kit_driver);
    CHECK_EQ_U64(test, open.answered, 1u);
    CHECK(test, prepare_fresh_target());
    pageline_take_over(&takeover_driver, open);
    CHECK(test, takeover_driver.slots[0].phase == PAGELINE_CLOSING);
    CHECK_EQ_U64(test, takeover_driver.slots[0].close_code, WSFRAME_CLOSE_GOING_AWAY);
    port = pageline_driver(&takeover_driver);
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, pageline_kit_last_close(client), WSFRAME_CLOSE_GOING_AWAY);
    CHECK(test, client->closed);
}

static void t_still_open_and_take_over_tolerate_null(ctest_t *test) {
    drv_open open = pageline_still_open(NULL);
    CHECK_EQ_U64(test, open.fresh, 0);
    CHECK_EQ_U64(test, open.answered, 0);
    pageline_take_over(NULL, open);
    CHECK(test, pageline_still_open(&takeover_driver).answered == 0);
}

CTEST_SUITE("pageline_over",
            {"fresh_and_partial_head_classification", t_fresh_and_partial_head_classification},
            {"established_and_transient_classification", t_established_and_transient_classification},
            {"take_over_reopens_fresh_slot", t_take_over_reopens_fresh_slot},
            {"take_over_rebinds_open_slot_and_partial_frame", t_take_over_rebinds_open_slot_and_partial_frame},
            {"take_over_closes_unparked_answered_slot_with_1001", t_take_over_closes_unparked_answered_slot_with_1001},
            {"still_open_and_take_over_tolerate_null", t_still_open_and_take_over_tolerate_null})
