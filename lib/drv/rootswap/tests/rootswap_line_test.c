#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/bytes.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootswap/tests/rootswap_line_kit.h"
#include "lib/fmt/wsframe/wsframe.h"
#include "lib/io/posix_own/posix_own.h"

enum { SW_FAKE_SO_BYTES = 4096, SW_FAKE_HEAD_BYTES = 256, SW_WS_LEN_16 = 126 };

static const char HELD_TWO[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"},{\"at\":\"/bar\",\"mark\":\"1\"}]}";

static bool sw_line_has_text(const sw_client *client, const char *needle) {
    size_t len = strlen(needle);
    if (client->output_len < len) return false;
    for (size_t index = 0; index + len <= client->output_len; index++) {
        if (memcmp(client->output + index, needle, len) == 0) return true;
    }
    return false;
}

static size_t sw_ws_body(const sw_client *client) {
    for (size_t index = 4u; index <= client->output_len; index++) {
        if (memcmp(client->output + index - 4u, "\r\n\r\n", 4u) == 0) return index;
    }
    return 0;
}

static size_t sw_ws_payload(const sw_client *client, size_t offset, uint8_t len_code) {
    if (len_code != SW_WS_LEN_16) return len_code;
    if (offset + 4u > client->output_len) return client->output_len;
    return core_load_be16(client->output + offset + 2u);
}

static uint16_t sw_line_close_code(const sw_client *client) {
    size_t offset = sw_ws_body(client);
    uint16_t code = 0;
    while (offset != 0 && offset + 2u <= client->output_len) {
        uint8_t opcode = client->output[offset] & 0x0Fu;
        uint8_t len_code = client->output[offset + 1u] & 0x7Fu;
        size_t head = len_code == SW_WS_LEN_16 ? 4u : 2u;
        size_t payload = sw_ws_payload(client, offset, len_code);
        if (offset + head + payload > client->output_len) break;
        if (opcode == 8u && payload >= 2u) code = core_load_be16(client->output + offset + head);
        offset += head + payload;
    }
    return code;
}

static void check_swapped_gone(ctest_t *test) {
    uint32_t gone = 0;
    for (uint32_t index = 0; index < SW_CLIENTS; index++) {
        if (sw_line_has_text(&sw_net_state.clients[index], "\"n\":2,\"gone\":[\"/nights\"]")) gone++;
    }
    CHECK_EQ_U64(test, gone, SW_CLIENTS);
    CHECK_EQ_U64(test, sw_net_state.listens, 1);
    CHECK_EQ_U64(test, sw_net_state.closes, 0);
    CHECK(test, sw_seen_b.state_calls > 0);
    CHECK(test, sw_seen_b.person_calls > 0);
}

static void t_twenty_four_open_lines_swap_to_new_app(ctest_t *test) {
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    CHECK(test, root_calm(rootswap_one.running.memory));
    CHECK(test, root_rests(rootswap_one.running.memory));
    sw_offer_cfg_b = true;
    CHECK(test, sw_line_turn_until(1));
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, sw_line_running(), 1);
    for (uint32_t turn = 0; turn < 12; turn++) {
        simclock_advance(&fx_clock, PAGELINE_POLL_MS);
        CHECK_EQ_I64(test, rootswap_turn(&rootswap_one), ROOT_GOING);
    }
    check_swapped_gone(test);
}

static void t_half_message_blocks_calm_and_carries_over(ctest_t *test) {
    static root_line_parked parked;
    static pageline target;
    pageline_config config;
    size_t flen;
    drv_turn shut_turn = {.shut = true, .starts = 1};
    drv port;
    CHECK(test, sw_line_start(true) && sw_line_open_all());
    flen = sw_line_frame(HELD_TWO);
    CHECK(test, flen > 10u && sw_line_feed(&sw_net_state.clients[7], sw_frame_scratch, 10u));
    CHECK_EQ_I64(test, rootswap_turn(&rootswap_one), ROOT_GOING);
    CHECK(test, !root_calm(rootswap_one.running.memory) && !root_rests(rootswap_one.running.memory));
    CHECK(test, sw_line_feed(&sw_net_state.clients[7], sw_frame_scratch + 10u, flen - 10u));
    port = rootswap_one.running.memory->loop.drivers[rootswap_one.running.memory->loop.config.driver_count - 2u];
    shut_turn.starts = evhost_starts(&rootswap_one.running.memory->host);
    port.turn(port.self, &shut_turn);
    CHECK_EQ_U64(test, rootswap_one.running.memory->pageline.server.slots[7].record.page_count, 1);
    root_line_park(rootswap_one.running.memory, &parked);
    config = rootswap_one.running.memory->pageline.server.config;
    CHECK(test, pageline_init(&target, &config));
    root_line_restore(rootswap_one.running.memory, &parked);
    target.slots[7] = rootswap_one.running.memory->pageline.server.slots[7];
    target.slots[7].reader.message_buf = NULL;
    pageline_take_over(&target, (drv_open){.answered = 1u << 7});
    CHECK(test, target.slots[7].reader.message_buf == target.slots[7].in_buf);
    shut_turn.shut = false;
    port = pageline_driver(&target);
    port.turn(port.self, &shut_turn);
    CHECK_EQ_U64(test, target.slots[7].record.page_count, 2);
}

static void t_exchange_back_keeps_all_twenty_four_open_lines(ctest_t *test) {
    uint32_t changed = 0;
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    swap_kit.settles_that_fail = 1;
    sw_offer_cfg_b = true;
    CHECK(test, sw_line_turn_until(1));
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_BACK);
    CHECK_EQ_U64(test, sw_line_running(), 0);
    sw_seen_a.mark = 2;
    sw_seen_a.state = PAGELINE_PAGE_CHANGED;
    for (uint32_t turn = 0; turn < 12; turn++) {
        simclock_advance(&fx_clock, PAGELINE_POLL_MS);
        CHECK_EQ_I64(test, rootswap_turn(&rootswap_one), ROOT_GOING);
    }
    for (uint32_t index = 0; index < SW_CLIENTS; index++) {
        if (sw_line_has_text(&sw_net_state.clients[index], "\"changed\":[\"/nights\"]")) changed++;
    }
    CHECK_EQ_U64(test, changed, SW_CLIENTS);
    CHECK_EQ_U64(test, sw_net_state.listens, 1);
    CHECK_EQ_U64(test, sw_net_state.closes, 0);
}

static pown_search fake_search;
static _Alignas(SW_FAKE_SO_BYTES) unsigned char fake_region[SW_FAKE_SO_BYTES];

__attribute__((noinline)) static bool fake_search_open(void) {
    uintptr_t start = pown_address(fake_region);
    memset(&fake_search, 0, sizeof fake_search);
    fake_search.file = (pown_span){start + SW_FAKE_HEAD_BYTES, start + SW_FAKE_SO_BYTES};
    fake_search.parts[0] = fake_search.file;
    fake_search.part_count = 1;
    return pown_open();
}

static void check_no_old_app(ctest_t *test) {
    CHECK(test, !sw_line_has_old_app(&rootswap_memories[1].pageline, sizeof rootswap_memories[1].pageline));
    CHECK(test, !sw_line_has_old_app(&rootswap_one.parked_line, sizeof rootswap_one.parked_line));
    CHECK(test, !sw_line_has_old_app(&rootswap_memories[0].pageline, sizeof rootswap_memories[0].pageline));
    CHECK(test, rootswap_memories[1].pageline.line == &sw_seats[1].line);
    CHECK(test, rootswap_memories[1].pageline.server.config.asks.context == &rootswap_memories[1]);
}

static void t_address_search_finds_no_old_app_pointer(ctest_t *test) {
    pown_result found = POWN_GOING;
    CHECK(test, fake_search_open());
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    sw_offer_cfg_b = true;
    CHECK(test, sw_line_turn_until(1));
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, sw_line_running(), 1);
    check_no_old_app(test);
    pown_mark();
    CHECK_EQ_I64(test, pown_begin(&fake_search), POWN_GOING);
    while (found == POWN_GOING) found = pown_turn(&fake_search);
    CHECK_EQ_I64(test, found, POWN_NOTHING);
}

static uint32_t count_closed_1001(void) {
    uint32_t closed_1001 = 0;
    for (uint32_t index = 0; index < SW_CLIENTS; index++) {
        if (sw_line_close_code(&sw_net_state.clients[index]) == WSFRAME_CLOSE_GOING_AWAY && sw_net_state.clients[index].closed) {
            closed_1001++;
        }
    }
    return closed_1001;
}

static void t_new_app_without_line_block_closes_with_1001(ctest_t *test) {
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    sw_cfg_b_has_line = false;
    sw_offer_cfg_b = true;
    CHECK(test, sw_line_turn_until(1));
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, sw_line_running(), 1);
    CHECK_EQ_U64(test, count_closed_1001(), SW_CLIENTS);
    CHECK(test, !sw_net_state.listener_open);
    CHECK(test, !rootswap_one.running.memory->pageline.listening);
    CHECK(test, fx_said_error("--line-port needs a line handler"));
    CHECK_EQ_U64(test, fx_said_count("--line-port needs a line handler"), 1);
}

static void t_new_host_without_line_port_closes_with_1001(ctest_t *test) {
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    sw_drop_next_line_port = true;
    sw_offer_cfg_b = true;
    CHECK(test, sw_line_turn_until(1));
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, sw_line_running(), 1);
    CHECK_EQ_U64(test, count_closed_1001(), SW_CLIENTS);
    CHECK(test, !sw_net_state.listener_open);
    CHECK(test, !rootswap_one.running.memory->pageline.listening);
}

CTEST_SUITE("rootswap_line",
            {"twenty_four_open_lines_swap_to_new_app", t_twenty_four_open_lines_swap_to_new_app},
            {"half_message_blocks_calm_and_carries_over", t_half_message_blocks_calm_and_carries_over},
            {"exchange_back_keeps_all_twenty_four_open_lines", t_exchange_back_keeps_all_twenty_four_open_lines},
            {"address_search_finds_no_old_app_pointer", t_address_search_finds_no_old_app_pointer},
            {"new_app_without_line_block_closes_with_1001", t_new_app_without_line_block_closes_with_1001},
            {"new_host_without_line_port_closes_with_1001", t_new_host_without_line_port_closes_with_1001})
