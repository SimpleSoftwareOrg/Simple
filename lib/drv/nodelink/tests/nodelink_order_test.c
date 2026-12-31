#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/nodelink/tests/kit.h"

static void check_sent(ctest_t *test, uint32_t index, const kit_order *order) {
    const kit_sent *row = &kit.sent[index];
    CHECK_EQ_U64(test, row->receiver, order->node);
    CHECK_EQ_U64(test, row->want.node, order->node);
    CHECK_EQ_U64(test, row->want.key.seq, order->seq);
    CHECK_EQ_U64(test, row->want.verb, order->verb);
    CHECK_EQ_U64(test, row->want.job, 9u);
}

static void t_order(ctest_t *test) {
    const kit_order orders[] = {
        {.seq = 11, .node = 2, .verb = NODEWORK_RUN},
        {.seq = 12, .node = 4, .verb = NODEWORK_STOP},
        {.seq = 999, .node = 1, .verb = NODEWORK_FORGET},
    };
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    for (uint32_t index = 0; index < 3u; index++) {
        CHECK(test, kit_order_push(&orders[index]));
        CHECK(test, nodelink_kit_turn());
        CHECK_EQ_U64(test, kit.sent_count, index + 1u);
        check_sent(test, index, &orders[index]);
    }
    evhost_close(&kit.host);
    CHECK(test, nodelink_kit_start());
    CHECK_EQ_U64(test, kit.sent_count, 4u);
    check_sent(test, 3, &orders[2]);
    CHECK(test, nodelink_kit_turn());
    CHECK_EQ_U64(test, kit.sent_count, 4u);
    CHECK_EQ_U64(test, kit.last_beat.starts, 2u);
}

static void t_dropped(ctest_t *test) {
    const kit_order lost = {.seq = 11, .node = 2, .verb = NODEWORK_RUN};
    const kit_order next = {.seq = 12, .node = 3, .verb = NODEWORK_RUN};
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    kit.deaf = true;
    CHECK(test, kit_order_push(&lost));
    CHECK(test, nodelink_kit_turn());
    kit.deaf = false;
    CHECK(test, kit_order_push(&next));
    CHECK(test, nodelink_kit_turn());
    CHECK_EQ_U64(test, kit.sent_count, 1u);
    check_sent(test, 0, &next);
}

static bool takes(uint16_t system, uint16_t kind, uint32_t len) {
    static const nodework_want want = {.key = {.seq = 1, .cluster = 1, .epoch = 1}, .verb = NODEWORK_STOP};
    const drv port = nodelink_driver(&kit.link);
    const evhost_delivery delivery = {.system = system, .head = {.kind = kind, .len = len},
                                      .payload = (const unsigned char *)&want};
    return port.ops->take(port.self, &delivery);
}

static void t_foreign(ctest_t *test) {
    nodelink_kit_reset();
    CHECK(test, nodelink_kit_start());
    CHECK(test, takes(KIT_SYSTEM, KIT_WANT, sizeof(nodework_want)));
    CHECK(test, !takes(KIT_SYSTEM + 1, KIT_WANT, sizeof(nodework_want)));
    CHECK(test, !takes(KIT_SYSTEM, KIT_REPORT, sizeof(nodework_want)));
    CHECK(test, !takes(KIT_SYSTEM, KIT_WANT, sizeof(nodework_want) - 8u));
    CHECK_EQ_U64(test, kit.sent_count, 1u);
}

CTEST_SUITE("nodelink_order",
            {"an_order_goes_to_its_node", t_order},
            {"an_order_that_cannot_be_sent_is_dropped", t_dropped},
            {"another_delivery_is_a_wiring_fault", t_foreign})
