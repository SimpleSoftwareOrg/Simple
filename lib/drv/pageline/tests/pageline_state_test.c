#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

static void t_mark_poll_rate_250ms_and_coalesced_changed(ctest_t *test) {
    static const char hello[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"},{\"at\":\"/bar\",\"mark\":\"1\"}]}}";
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", hello);
    pageline_kit_wait(PAGELINE_POLL_MS - 1u);
    pageline_kit_state.mark = 2u;
    pageline_kit_set_page("/nights", 2u, false);
    pageline_kit_set_page("/bar", 2u, false);
    pageline_kit_state.state_calls = 0;
    pageline_kit_turns(1);
    CHECK_EQ_U64(test, pageline_kit_state.state_calls, 0u);
    pageline_kit_wait(1u);
    pageline_kit_turns(3);
    CHECK(test, pageline_kit_output_contains(client, "\"n\":2,\"changed\":[\"/nights\",\"/bar\"],\"mark\":\"2\""));
}

static void t_turn_asks_capped_and_fair_across_24_lines(ctest_t *test) {
    static const char hello[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/nights\",\"mark\":\"1\"},{\"at\":\"/bar\",\"mark\":\"1\"}]}}";
    uint32_t max_turn_asks = 0;
    CHECK(test, pageline_kit_start());
    for (uint32_t index = 0; index < PAGELINE_LINES; index++) {
        pageline_kit_state.forced_person = index + 1u;
        CHECK(test, pageline_kit_greet("page01", hello) != NULL);
    }
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_state.mark = 2u;
    for (uint32_t round = 0; round < 6u; round++) {
        pageline_kit_turn(0);
        if (pageline_kit_state.state_calls_turn > max_turn_asks) max_turn_asks = pageline_kit_state.state_calls_turn;
    }
    CHECK(test, max_turn_asks > 0u && max_turn_asks <= PAGELINE_TURN_ASKS);
}

static void t_gone_removes_page_and_changed_not_repeated(ctest_t *test) {
    static const char hello[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[{\"at\":\"/money\",\"mark\":\"1\"},{\"at\":\"/nights\",\"mark\":\"1\"}]}}";
    pageline_kit_client *client;
    size_t offset;
    pageline_kit_frame frame;
    CHECK(test, pageline_kit_start());
    pageline_kit_set_page("/money", 1u, true);
    pageline_kit_set_page("/nights", 2u, false);
    pageline_kit_state.mark = 2u;
    client = pageline_kit_greet("page01", hello);
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_turns(4);
    offset = pageline_kit_ws_offset(client);
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, "\"gone\":[\"/money\"]"));
    CHECK(test, pageline_kit_next_frame(client, &offset, &frame));
    CHECK(test, pageline_kit_frame_contains(&frame, "\"changed\":[\"/nights\"],\"mark\":\"2\""));
    pageline_kit_wait(PAGELINE_POLL_MS);
    pageline_kit_state.mark = 3u;
    pageline_kit_turns(4);
    CHECK(test, !pageline_kit_next_frame(client, &offset, &frame));
}

static void t_alive_every_20s_and_quiet_60s_exact(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_greet("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}");
    pageline_kit_wait(PAGELINE_ALIVE_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !pageline_kit_output_contains(client, "\"alive\":true"));
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, pageline_kit_output_contains(client, "\"n\":2,\"alive\":true,\"mark\":\"1\""));
    pageline_kit_wait(PAGELINE_QUIET_MS - PAGELINE_ALIVE_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !client->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, client->closed);
}

static void t_stall_closes_non_reading_phone_at_10s(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_open("page01");
    client->window = client->out_len;
    CHECK(test, pageline_kit_feed_text(client, "{\"v\":1,\"hello\":{\"mark\":\"1\"}}"));
    pageline_kit_turns(2);
    CHECK(test, !client->closed);
    pageline_kit_wait(PAGELINE_STALL_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !client->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, client->closed);
    CHECK(test, pageline_kit_slots_clean());
}

static void t_progress_resets_stall_deadline(ctest_t *test) {
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_open("page01");
    client->window = client->out_len;
    CHECK(test, pageline_kit_feed_text(client, "{\"v\":1,\"hello\":{\"mark\":\"1\"}}"));
    pageline_kit_turns(1);
    pageline_kit_wait(9000u);
    client->window += 1u;
    pageline_kit_turns(1);
    pageline_kit_wait(9999u);
    pageline_kit_turns(1);
    CHECK(test, !client->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, client->closed);
}

CTEST_SUITE("pageline_state",
            {"mark_poll_rate_250ms_and_coalesced_changed", t_mark_poll_rate_250ms_and_coalesced_changed},
            {"turn_asks_capped_and_fair_across_24_lines", t_turn_asks_capped_and_fair_across_24_lines},
            {"gone_removes_page_and_changed_not_repeated", t_gone_removes_page_and_changed_not_repeated},
            {"alive_every_20s_and_quiet_60s_exact", t_alive_every_20s_and_quiet_60s_exact},
            {"stall_closes_non_reading_phone_at_10s", t_stall_closes_non_reading_phone_at_10s},
            {"progress_resets_stall_deadline", t_progress_resets_stall_deadline})
