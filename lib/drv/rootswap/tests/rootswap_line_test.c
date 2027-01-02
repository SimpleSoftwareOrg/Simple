#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/bytes.h"
#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootswap/tests/rootswap_line_kit.h"
#include "lib/fmt/wsframe/wsframe.h"
#include "lib/io/posix_own/posix_own.h"

enum { SW_FAKE_SO_BYTES = 4096, SW_FAKE_HEAD_BYTES = 256, SW_WS_LEN_16 = 126, SW_TURNS_BEFORE = 3 };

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

static void check_ports_of_the_new_app(ctest_t *test) {
    CHECK(test, sw_seen_a.mark_context == &sw_seen_a && sw_seen_b.mark_context == &sw_seen_b && sw_seen_b.state_context == &sw_seen_b);
    CHECK(test, sw_seen_b.has_line);
    CHECK(test, sw_seen_b.log.plan == &rootswap_one.running.memory->host.plan && sw_seen_a.log.plan != sw_seen_b.log.plan);
    CHECK(test, sw_seen_b.log.starts > sw_seen_a.log.starts);
}

static void t_twenty_open_lines_swap_to_new_app(ctest_t *test) {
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
    check_ports_of_the_new_app(test);
}

static void t_the_log_that_a_page_gets_can_only_be_read(ctest_t *test) {
    unsigned char byte = 0;
    size_t len = 0;
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    simclock_advance(&fx_clock, PAGELINE_POLL_MS);
    CHECK_EQ_I64(test, rootswap_turn(&rootswap_one), ROOT_GOING);
    const ports_kfs_t files = sw_seen_a.log.files;
    const core_str_t name = sw_seen_a.log.name;
    CHECK(test, sw_seen_a.has_line && sw_seen_a.log.end > 0);
    CHECK_EQ_I64(test, files.ops->read_at(files.ctx, name, (ports_kfs_window_t){.buf = &byte, .cap = sizeof byte}, &len), PORTS_KFS_OK);
    CHECK_EQ_U64(test, len, sizeof byte);
    CHECK(test, files.ops->append_sync == NULL && files.ops->replace == NULL && files.ops->truncate == NULL && files.ops->remove == NULL);
}

static size_t sw_line_fragment(uint8_t first_byte, const char *text, unsigned char *out) {
    static const uint8_t mask[4] = {0x37, 0xFA, 0x21, 0x3D};
    size_t len = strlen(text);
    if (len > 125u) return 0;
    out[0] = first_byte;
    out[1] = (uint8_t)(0x80u | len);
    memcpy(out + 2u, mask, sizeof mask);
    for (size_t index = 0; index < len; index++) out[6u + index] = (uint8_t)((uint8_t)text[index] ^ mask[index & 3u]);
    return 6u + len;
}

static void check_half_message_fed(ctest_t *test, size_t flen, size_t frag_a, const unsigned char *frag_buf) {
    CHECK(test, flen > 10u && frag_a > 0);
    CHECK(test, sw_line_feed(&sw_net_state.clients[7], sw_frame_scratch, 10u));
    CHECK(test, sw_line_feed(&sw_net_state.clients[8], frag_buf, frag_a));
    CHECK_EQ_I64(test, rootswap_turn(&rootswap_one), ROOT_GOING);
    CHECK(test, root_calm(rootswap_one.running.memory) && root_rests(rootswap_one.running.memory));
}

static void check_half_message_finished(ctest_t *test, size_t flen, size_t frag_b, const unsigned char *frag_buf) {
    const pageline *server = &rootswap_one.running.memory->pageline.server;
    CHECK_EQ_U64(test, server->slots[7].record.page_count, 1);
    CHECK_EQ_U64(test, server->slots[8].record.page_count, 1);
    CHECK(test, server->slots[7].reader.message_buf == server->slots[7].in_buf);
    CHECK(test, sw_line_feed(&sw_net_state.clients[7], sw_frame_scratch + 10u, flen - 10u));
    CHECK(test, sw_line_feed(&sw_net_state.clients[8], frag_buf, frag_b));
    simclock_advance(&fx_clock, PAGELINE_POLL_MS);
    CHECK_EQ_I64(test, rootswap_turn(&rootswap_one), ROOT_GOING);
    CHECK_EQ_U64(test, server->slots[7].record.page_count, 2);
    CHECK_EQ_U64(test, server->slots[8].record.page_count, 2);
}

static void t_half_message_is_calm_and_carries_over(ctest_t *test) {
    static const char frag_head[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"},";
    static const char frag_tail[] = "{\"at\":\"/bar\",\"mark\":\"1\"}]}";
    unsigned char part_a[64];
    unsigned char part_b[64];
    size_t flen;
    size_t len_a = sw_line_fragment(0x01u, frag_head, part_a);
    size_t len_b = sw_line_fragment(0x80u, frag_tail, part_b);
    CHECK(test, sw_line_start(true) && sw_line_open_all());
    flen = sw_line_frame(HELD_TWO);
    check_half_message_fed(test, flen, len_a, part_a);
    sw_offer_cfg_b = true;
    CHECK(test, sw_line_turn_until(1));
    CHECK_EQ_I64(test, swap_kit.end, ROOTSWAP_SWITCHED);
    CHECK_EQ_U64(test, sw_line_running(), 1);
    check_half_message_finished(test, flen, len_b, part_b);
}

static void t_exchange_back_keeps_all_twenty_open_lines(ctest_t *test) {
    uint32_t changed = 0;
    uint64_t starts_before;
    CHECK(test, sw_line_start(true));
    CHECK(test, sw_line_open_all());
    starts_before = sw_seen_a.log.starts;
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
    CHECK(test, starts_before > 0 && sw_seen_a.log.starts > starts_before);
    CHECK_EQ_U64(test, sw_seen_b.mark_calls + sw_seen_b.state_calls, 0);
    CHECK_EQ_U64(test, sw_net_state.listens, 1);
    CHECK_EQ_U64(test, sw_net_state.closes, 0);
}

static size_t sw_line_place(const sw_client *client, const char *needle) {
    const size_t len = strlen(needle);
    for (size_t index = 0; index + len <= client->output_len; index++) {
        if (memcmp(client->output + index, needle, len) == 0) return index;
    }
    return 0;
}

static bool sw_exchange_with_a_list_in_each_turn(uint32_t *fed) {
    static const char list[] = "{\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"}],\"ask\":true,\"list\":7}";
    const size_t len = sw_line_frame(list);
    for (uint32_t turn = 0; turn < SWAP_KIT_TURNS && swap_kit.ends == 0; turn++) {
        if (turn == SW_TURNS_BEFORE) sw_offer_cfg_b = true;
        if (turn < SW_CLIENTS && !sw_line_feed(&sw_net_state.clients[turn], sw_frame_scratch, len)) return false;
        *fed += turn < SW_CLIENTS ? 1u : 0u;
        (void)sw_line_turn_once();
    }
    for (uint32_t index = 0; index < 2u * SW_CLIENTS; index++) (void)sw_line_turn_once();
    return swap_kit.end == ROOTSWAP_SWITCHED;
}

typedef struct sw_list_count {
    uint32_t by_old;
    uint32_t by_new;
    uint32_t told;
} sw_list_count;

static sw_list_count sw_count_lists(void) {
    sw_list_count count = {0};
    for (uint32_t index = 0; index < SW_CLIENTS; index++) {
        const size_t checked = sw_line_place(&sw_net_state.clients[index], "\"checked\":true,\"list\":7");
        const size_t gone = sw_line_place(&sw_net_state.clients[index], "\"gone\":[\"/nights\"]");
        count.told += gone > 0 ? 1u : 0u;
        count.by_old += checked > 0 && checked < gone ? 1u : 0u;
        count.by_new += checked > gone ? 1u : 0u;
    }
    return count;
}

static void t_a_list_asked_in_an_exchange_is_checked_by_one_side(ctest_t *test) {
    uint32_t fed = 0;
    CHECK(test, sw_line_start(true) && sw_line_open_all());
    CHECK(test, sw_exchange_with_a_list_in_each_turn(&fed));
    const sw_list_count count = sw_count_lists();
    fprintf(stderr, "list checked by the old application: %u, by the new one: %u\n", count.by_old, count.by_new);
    CHECK_EQ_U64(test, count.told, SW_CLIENTS);
    CHECK(test, count.by_old > 0 && count.by_new > 0);
    CHECK_EQ_U64(test, count.by_old + count.by_new, fed);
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
    CHECK(test, rootswap_memories[1].pageline.line == sw_seats[1].page.line);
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
            {"twenty_open_lines_swap_to_new_app", t_twenty_open_lines_swap_to_new_app},
            {"the_log_that_a_page_gets_can_only_be_read", t_the_log_that_a_page_gets_can_only_be_read},
            {"half_message_is_calm_and_carries_over", t_half_message_is_calm_and_carries_over},
            {"exchange_back_keeps_all_twenty_open_lines", t_exchange_back_keeps_all_twenty_open_lines},
            {"a_list_asked_in_an_exchange_is_checked_by_one_side",
             t_a_list_asked_in_an_exchange_is_checked_by_one_side},
            {"address_search_finds_no_old_app_pointer", t_address_search_finds_no_old_app_pointer},
            {"new_app_without_line_block_closes_with_1001", t_new_app_without_line_block_closes_with_1001},
            {"new_host_without_line_port_closes_with_1001", t_new_host_without_line_port_closes_with_1001})
