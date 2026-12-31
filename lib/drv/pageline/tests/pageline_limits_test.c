#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

static void append_held_pages(core_buf_t *text, uint32_t count) {
    core_buf_put_str(text, core_str_from_cstr("{\"held\":["));
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0) core_buf_put_char(text, ',');
        core_buf_put_str(text, core_str_from_cstr("{\"at\":\"/p"));
        core_buf_put_u64(text, index);
        core_buf_put_str(text, core_str_from_cstr("\",\"mark\":\"1\"}"));
    }
    core_buf_put_str(text, core_str_from_cstr("]}"));
}

static void t_record_and_driver_sizes_hold(ctest_t *test) {
    CHECK(test, sizeof(pageline_record) <= PAGELINE_RECORD_MAX);
    CHECK(test, PAGELINE_LINES == 24u);
    CHECK(test, PAGELINE_PER_PERSON == 4u);
    CHECK(test, PAGELINE_PAGES_MAX == 12u);
    CHECK(test, PAGELINE_ADDRESS_MAX == 128u);
}

static bool all_open(pageline_kit_client *const *clients, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (clients[index] == NULL || clients[index]->closed) return false;
    }
    return true;
}

static void t_four_lines_per_person_and_fifth_pushes_oldest(ctest_t *test) {
    pageline_kit_client *lines[5];
    pageline_kit_client *other;
    CHECK(test, pageline_kit_start());
    for (uint32_t index = 0; index < 4u; index++) {
        lines[index] = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    }
    CHECK(test, all_open(lines, 4u));
    other = pageline_kit_greet("page02", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CHECK(test, other != NULL && !other->closed);
    lines[4] = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    pageline_kit_turns(2);
    CHECK(test, lines[0]->closed);
    CHECK_EQ_U64(test, pageline_kit_last_close(lines[0]), 4001u);
    CHECK(test, all_open(lines + 1, 4u) && !other->closed);
}

static void t_twenty_four_lines_open_at_once(ctest_t *test) {
    pageline_kit_client *clients[PAGELINE_LINES];
    CHECK(test, pageline_kit_start());
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        pageline_kit_state.forced_person = index + 1u;
        clients[index] = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
        CHECK(test, clients[index] != NULL && !clients[index]->closed);
    }
    CHECK_EQ_U64(test, pageline_kit_open_slots(), PAGELINE_LINES);
}

static void t_no_room_accepts_then_closes_1013(ctest_t *test) {
    pageline_kit_client *first;
    pageline_kit_client *overflow;
    pageline_kit_client *evicting;
    CHECK(test, pageline_kit_start_capped(4u));
    pageline_kit_state.forced_person = 1u;
    for (uint32_t index = 0; index < 4u; index++) {
        pageline_kit_client *opened = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
        CHECK(test, opened != NULL && !opened->closed);
        if (index == 0) first = opened;
    }
    pageline_kit_state.forced_person = 2u;
    overflow = pageline_kit_open("page02");
    CHECK_EQ_U64(test, pageline_kit_status(overflow), 101u);
    CHECK_EQ_U64(test, pageline_kit_last_close(overflow), 1013u);
    CHECK(test, overflow->closed);
    pageline_kit_state.forced_person = 1u;
    evicting = pageline_kit_open("page01");
    CHECK_EQ_U64(test, pageline_kit_status(evicting), 101u);
    CHECK(test, !evicting->closed && first->closed);
    CHECK_EQ_U64(test, pageline_kit_last_close(first), 4001u);
}

static void t_held_pages_twelve_ok_thirteen_closed_1007(ctest_t *test) {
    static char message[2048];
    core_buf_t text;
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    CORE_BUF_START(&text, message);
    append_held_pages(&text, 12u);
    CHECK(test, pageline_kit_feed_text(client, core_buf_cstr(&text)));
    pageline_kit_turns(2);
    CHECK(test, !client->closed);
    CORE_BUF_START(&text, message);
    append_held_pages(&text, 13u);
    CHECK(test, pageline_kit_feed_text(client, core_buf_cstr(&text)));
    pageline_kit_turns(2);
    CHECK(test, client->closed);
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1007u);
}

static void t_address_128_ok_and_129_closed_1007(ctest_t *test) {
    static char message[512];
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    memset(message, 'a', sizeof message);
    memcpy(message, "{\"held\":[{\"at\":\"/", 17u);
    memcpy(message + 17u + 127u, "\",\"mark\":\"1\"}]}", 16u);
    CHECK(test, pageline_kit_feed_text(client, message));
    pageline_kit_turns(2);
    CHECK(test, !client->closed);
    memset(message, 'a', sizeof message);
    memcpy(message, "{\"held\":[{\"at\":\"/", 17u);
    memcpy(message + 17u + 128u, "\",\"mark\":\"1\"}]}", 16u);
    CHECK(test, pageline_kit_feed_text(client, message));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(client), 1007u);
}

static void t_message_16384_ok_and_16385_closed_1009(ctest_t *test) {
    static char payload[PAGELINE_IN_MAX + 2u];
    pageline_kit_client *first;
    pageline_kit_client *second;
    CHECK(test, pageline_kit_start());
    first = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    memset(payload, 'x', PAGELINE_IN_MAX);
    memcpy(payload, "{\"x\":\"", 6u);
    memcpy(payload + PAGELINE_IN_MAX - 2u, "\"}", 2u);
    CHECK(test, pageline_kit_feed_frame(first, 1u, payload, PAGELINE_IN_MAX));
    pageline_kit_turns(2);
    CHECK(test, !first->closed);
    second = pageline_kit_greet("page02", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    memset(payload, 'x', PAGELINE_IN_MAX + 1u);
    memcpy(payload, "{\"x\":\"", 6u);
    memcpy(payload + PAGELINE_IN_MAX - 1u, "\"}", 2u);
    CHECK(test, pageline_kit_feed_frame(second, 1u, payload, PAGELINE_IN_MAX + 1u));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(second), 1009u);
}

static void feed_alives(ctest_t *test, pageline_kit_client *client, uint32_t count) {
    for (uint32_t step = 0; step < count; step++) {
        CHECK(test, pageline_kit_feed_text(client, "{\"alive\":1}"));
        pageline_kit_turns(1);
    }
}

static void t_rate_limit_120_ok_121_closes_1008(ctest_t *test) {
    pageline_kit_client *first;
    pageline_kit_client *second;
    CHECK(test, pageline_kit_start());
    first = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    feed_alives(test, first, 119u);
    pageline_kit_wait(59999u);
    CHECK(test, !first->closed);
    CHECK(test, pageline_kit_feed_text(first, "{\"alive\":1}"));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(first), 1008u);
    second = pageline_kit_greet("page02", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    feed_alives(test, second, 59u);
    pageline_kit_wait(30000u);
    feed_alives(test, second, 60u);
    pageline_kit_wait(29999u);
    CHECK(test, !second->closed);
    pageline_kit_wait(1u);
    CHECK(test, pageline_kit_feed_text(second, "{\"alive\":1}"));
    pageline_kit_turns(2);
    CHECK(test, !second->closed);
}

static void feed_pongs(ctest_t *test, pageline_kit_client *client, uint32_t count) {
    for (uint32_t step = 0; step < count; step++) {
        CHECK(test, pageline_kit_feed_frame(client, 10u, "p", 1u));
        pageline_kit_turns(1);
    }
}

static size_t pack_fragments(unsigned char *out, size_t cap, uint32_t count, bool first) {
    static const unsigned char mask[4] = {1u, 2u, 3u, 4u};
    if ((size_t)count * 6u > cap) return 0;
    for (uint32_t index = 0; index < count; index++) {
        out[index * 6u] = (first && index == 0) ? 0x01u : 0x00u;
        out[index * 6u + 1u] = 0x80u;
        memcpy(out + index * 6u + 2u, mask, sizeof mask);
    }
    return (size_t)count * 6u;
}

static void t_read_loop_bounded_and_asks_another_turn(ctest_t *test) {
    static char payload[PAGELINE_IN_MAX];
    pageline_kit_client *client;
    size_t start_taken;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    start_taken = client->taken;
    memset(payload, 'x', sizeof payload);
    memcpy(payload, "{\"x\":\"", 6u);
    memcpy(payload + sizeof payload - 2u, "\"}", 2u);
    CHECK(test, pageline_kit_feed_frame(client, 1u, payload, sizeof payload));
    pageline_kit_turn(0);
    CHECK_EQ_U64(test, client->taken - start_taken, (size_t)PAGELINE_READ_CHUNKS * PAGELINE_RECV_CHUNK);
    CHECK_EQ_U64(test, pageline_kit_idle(), 0u);
    pageline_kit_turn(0);
    CHECK_EQ_U64(test, client->taken, client->given_len);
    CHECK(test, !client->closed);
    CHECK_EQ_U64(test, pageline_kit_idle(), PAGELINE_IDLE_MS);
}

static void t_pong_rate_limit_120_ok_121_closes_1008(ctest_t *test) {
    pageline_kit_client *first;
    pageline_kit_client *second;
    CHECK(test, pageline_kit_start());
    first = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    feed_pongs(test, first, 119u);
    pageline_kit_wait(59999u);
    CHECK(test, !first->closed);
    CHECK(test, pageline_kit_feed_frame(first, 10u, "p", 1u));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_last_close(first), 1008u);
    second = pageline_kit_greet("page02", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    feed_pongs(test, second, 59u);
    pageline_kit_wait(30000u);
    feed_pongs(test, second, 60u);
    pageline_kit_wait(30000u);
    CHECK(test, pageline_kit_feed_frame(second, 10u, "p", 1u));
    pageline_kit_turns(2);
    CHECK(test, !second->closed);
}

static void feed_fragments(ctest_t *test, pageline_kit_client *client, uint32_t count, bool first) {
    static unsigned char burst[768];
    size_t len = pack_fragments(burst, sizeof burst, count, first);
    CHECK(test, len > 0 && pageline_kit_feed(client, burst, len));
    pageline_kit_turns(1);
}

static void check_fragment_rollover(ctest_t *test) {
    pageline_kit_client *second = pageline_kit_greet("page02", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    feed_fragments(test, second, 59u, true);
    pageline_kit_wait(30000u);
    CHECK(test, pageline_kit_feed_frame(second, 10u, "p", 1u));
    pageline_kit_turns(1);
    feed_fragments(test, second, 59u, false);
    pageline_kit_wait(30000u);
    feed_fragments(test, second, 59u, false);
    CHECK(test, !second->closed);
    feed_fragments(test, second, 2u, false);
    pageline_kit_turns(1);
    CHECK_EQ_U64(test, pageline_kit_last_close(second), 1008u);
}

static void t_fragment_rate_limit_120_ok_121_closes_1008(ctest_t *test) {
    pageline_kit_client *first;
    CHECK(test, pageline_kit_start());
    first = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    feed_fragments(test, first, 119u, true);
    pageline_kit_wait(59999u);
    CHECK(test, !first->closed);
    feed_fragments(test, first, 1u, false);
    pageline_kit_turns(1);
    CHECK_EQ_U64(test, pageline_kit_last_close(first), 1008u);
    check_fragment_rollover(test);
}

CTEST_SUITE("pageline_limits",
            {"record_and_driver_sizes_hold", t_record_and_driver_sizes_hold},
            {"four_lines_per_person_and_fifth_pushes_oldest", t_four_lines_per_person_and_fifth_pushes_oldest},
            {"twenty_four_lines_open_at_once", t_twenty_four_lines_open_at_once},
            {"no_room_accepts_then_closes_1013", t_no_room_accepts_then_closes_1013},
            {"held_pages_twelve_ok_thirteen_closed_1007", t_held_pages_twelve_ok_thirteen_closed_1007},
            {"address_128_ok_and_129_closed_1007", t_address_128_ok_and_129_closed_1007},
            {"message_16384_ok_and_16385_closed_1009", t_message_16384_ok_and_16385_closed_1009},
            {"rate_limit_120_ok_121_closes_1008", t_rate_limit_120_ok_121_closes_1008},
            {"read_loop_bounded_and_asks_another_turn", t_read_loop_bounded_and_asks_another_turn},
            {"pong_rate_limit_120_ok_121_closes_1008", t_pong_rate_limit_120_ok_121_closes_1008},
            {"fragment_rate_limit_120_ok_121_closes_1008", t_fragment_rate_limit_120_ok_121_closes_1008})
