#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/uistream/tests/uistreamkit.h"

enum { SMALL_UNIT = 8, MIDDLE_UNIT = 3000, WIDE_UNIT = 40000, LINES = 7, FIFTH = 4, UNDECLARED = EV_SCOPE_KINDS + 60 };

enum { SETTLE_MS = 500, ROUND_MS = 200, FULL_MS = 9000, WIDE_ROUNDS = 60 };

static const char ALL_LINES[] = "{\"n\":1}\n{\"n\":2}\n{\"n\":3}\n{\"n\":4}\n{\"n\":5}\n{\"n\":6}\n{\"n\":7}\n";

static const char *const seven[] = {"{\"n\":1}", "{\"n\":2}", "{\"n\":3}", "{\"n\":4}", "{\"n\":5}", "{\"n\":6}", "{\"n\":7}"};

static uint8_t first_answer[HOSTSIM_UNIX_ANS_BYTES];

static uint32_t held_lines(void) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < uistreamkit.line_count; index++) held += uistreamkit.lines[index].held ? 1u : 0u;
    return held;
}

static void t_the_fifth_line_is_the_fifth_stored_action_over_a_held_push(ctest_t *test) {
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(true, false);
    (void)uistreamkit_client(10, ALL_LINES);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, uistreamkit.line_count, LINES);
    CHECK(test, held_lines() > 0);
    for (uint32_t index = 0; index < LINES; index++) {
        CHECK_EQ_U64(test, uistreamkit.lines[index].number, index + 1u);
        CHECK_EQ_STR(test, uistreamkit.lines[index].text, seven[index]);
    }
    CHECK_EQ_STR(test, uistreamkit.lines[FIFTH].text, "{\"n\":5}");
    CHECK(test, !uistreamkit.wrong);
    CHECK_EQ_I64(test, hostsim_stop(&uikit_sim), ROOT_EXIT_OK);
    CHECK(test, uikit_actions_are(seven, LINES));
}

static void t_each_connection_counts_from_one(ctest_t *test) {
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(true, false);
    CHECK(test, uistreamkit_more(uistreamkit_client(10, "{\"n\":1}\n"), 300, "{\"n\":3}\n"));
    CHECK(test, uistreamkit_more(uistreamkit_client(150, "{\"n\":2}\n"), 450, "{\"n\":4}\n"));
    CHECK(test, uistreamkit_go(1000));
    CHECK_EQ_U64(test, uistreamkit.line_count, 4);
    for (uint32_t index = 0; index < 4; index++) {
        CHECK_EQ_U64(test, uistreamkit.lines[index].number, index / 2u + 1u);
        CHECK_EQ_U64(test, uistreamkit.lines[index].conn, uistream_slot_of(&uikit_driver, index % 2u)->conn);
    }
}

static void t_a_new_client_in_the_same_slot_counts_from_one(ctest_t *test) {
    uint32_t client;
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(true, false);
    client = uistreamkit_client(10, "{\"n\":1}\n{\"n\":2}\n");
    CHECK(test, hostsim_unix_client_end(&uikit_unix, client, hostsim_now(&uikit_sim) + 300));
    CHECK(test, uistreamkit_go(1000));
    CHECK(test, hostsim_unix_settled(&uikit_unix, client));
    (void)uistreamkit_client(10, "{\"n\":3}\n");
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, uistreamkit.line_count, 3);
    CHECK_EQ_U64(test, uistreamkit.lines[1].number, 2);
    CHECK_EQ_U64(test, uistreamkit.lines[2].number, 1);
    CHECK_EQ_U64(test, uistreamkit.lines[2].conn, uistream_slot_of(&uikit_driver, 0)->conn);
    CHECK(test, uistreamkit.lines[2].conn != uistreamkit.lines[1].conn);
}

static void t_a_line_that_is_not_taken_is_not_noted(ctest_t *test) {
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(true, false);
    uikit_driver.config.kinds.action = UNDECLARED;
    (void)uistreamkit_client(10, "{\"n\":1}\n");
    CHECK(test, !uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, uistreamkit.line_count, 0);
}

static void t_what_a_close_cuts_off_is_not_noted(ctest_t *test) {
    uint32_t client;
    CHECK(test, uistreamkit_start(WIDE_UNIT));
    uistreamkit_watch(true, false);
    client = uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_more(client, 300, "\n"));
    CHECK(test, uistreamkit_go(1000));
    CHECK(test, hostsim_unix_settled(&uikit_unix, client));
    CHECK(test, uikit_view_of() != NULL && uikit_view_of()->last_reason == UI_CLOSED_BAD_FRAME);
    CHECK_EQ_U64(test, uistreamkit.line_count, 0);
    CHECK_EQ_U64(test, uistreamkit.units_noted, 0);
    CHECK(test, uistreamkit_delivered(client) > 0 && !uistreamkit.wrong);
}

static uint32_t pull(uint32_t client, uint32_t most) {
    return hostsim_unix_client_drain(&uikit_unix, client, most);
}

static void expect_units_whole(ctest_t *test, uint32_t rounds, uint32_t most) {
    for (uint32_t round = 0; round < rounds; round++) {
        (void)pull(1, most);
        CHECK(test, uistreamkit_go(ROUND_MS));
        CHECK(test, !uistreamkit.wrong);
        CHECK(test, uistreamkit_delivered(1) >= uistreamkit.bytes_noted);
        CHECK(test, uistreamkit_delivered(1) - uistreamkit.bytes_noted < uistreamkit_unit_len(uistreamkit.units_noted + 1u));
    }
}

static void t_a_unit_is_noted_whole_when_its_last_byte_left(ctest_t *test) {
    CHECK(test, uistreamkit_start(MIDDLE_UNIT));
    uistreamkit_watch(true, false);
    uistreamkit.endless = true;
    CHECK_EQ_U64(test, uistreamkit_client(10, NULL), 1);
    expect_units_whole(test, 40, 700);
    CHECK(test, uistreamkit.units_noted >= 8);
}

static void t_a_wide_unit_stays_whole_beside_a_full_queue(ctest_t *test) {
    CHECK(test, uistreamkit_start(WIDE_UNIT));
    uistreamkit_watch(true, false);
    uistreamkit.endless = true;
    CHECK_EQ_U64(test, uistreamkit_client(10, NULL), 1);
    expect_units_whole(test, WIDE_ROUNDS, HOSTSIM_UNIX_ANS_BYTES);
    CHECK(test, uistreamkit.units_noted >= 4);
}

static void t_too_many_small_units_wait_like_a_full_queue(ctest_t *test) {
    const uistream_slot *open;
    CHECK(test, uistreamkit_start(SMALL_UNIT));
    uistreamkit_watch(true, false);
    uistreamkit.endless = true;
    CHECK_EQ_U64(test, uistreamkit_client(10, NULL), 1);
    CHECK(test, uistreamkit_go(FULL_MS));
    open = uistream_slot_of(&uikit_driver, 0);
    CHECK_EQ_U64(test, open->phase, UISTREAM_OPEN);
    CHECK_EQ_U64(test, open->unit_count, UISTREAM_UNITS);
    CHECK_EQ_U64(test, open->stale, 1);
    CHECK_EQ_U64(test, uistreamkit.made[0], uistreamkit.units_noted + UISTREAM_UNITS);
    expect_units_whole(test, 20, HOSTSIM_UNIX_ANS_BYTES);
    CHECK(test, uistreamkit.units_noted > UISTREAM_UNITS);
}

static uint32_t longest_queue(bool noted) {
    uint32_t most = 0;
    if (!uistreamkit_start(WIDE_UNIT)) return 0;
    uistreamkit_watch(noted, false);
    uistreamkit.endless = true;
    (void)uistreamkit_client(10, NULL);
    for (uint32_t round = 0; round < WIDE_ROUNDS; round++) {
        (void)pull(1, HOSTSIM_UNIX_ANS_BYTES);
        if (!uistreamkit_go(ROUND_MS)) return 0;
        if (uistream_slot_of(&uikit_driver, 0)->send_len > most) most = uistream_slot_of(&uikit_driver, 0)->send_len;
    }
    return most;
}

static void t_without_the_call_nothing_is_kept(ctest_t *test) {
    uint32_t kept = longest_queue(true);
    CHECK(test, kept > UI_QUEUE_BYTES);
    CHECK(test, kept <= sizeof uistream_slot_of(&uikit_driver, 0)->send);
    CHECK(test, longest_queue(false) > 0);
    CHECK(test, longest_queue(false) <= UI_QUEUE_BYTES);
    CHECK(test, uistreamkit_delivered(1) > 2u * UISTREAM_SEND_BYTES - UI_QUEUE_BYTES);
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 0)->unit_count, 0);
}

static uint64_t slow_run(bool noted) {
    uint32_t client;
    if (!uistreamkit_start(MIDDLE_UNIT)) return 0;
    uistreamkit_watch(noted, false);
    uistreamkit.endless = true;
    client = uistreamkit_client(10, ALL_LINES);
    for (uint32_t round = 0; round < 80; round++) {
        if (!uistreamkit_go(1000)) return 0;
        if (hostsim_unix_settled(&uikit_unix, client)) break;
        (void)pull(client, 512);
    }
    return hostsim_unix_client_of(&uikit_unix, client)->closed_ms;
}

static void t_notes_change_neither_the_bytes_nor_the_end(ctest_t *test) {
    stream_view before;
    uint64_t ended = slow_run(false);
    const hostsim_unix_client *cli = hostsim_unix_client_of(&uikit_unix, 1);
    CHECK(test, ended > 0 && uikit_view_of() != NULL);
    if (cli == NULL || uikit_view_of() == NULL) return;
    before = *uikit_view_of();
    memcpy(first_answer, cli->answer, sizeof first_answer);
    CHECK_EQ_U64(test, uistreamkit.units_noted, 0);
    CHECK_EQ_U64(test, before.last_reason, UI_CLOSED_STALE_TIMEOUT);
    CHECK_EQ_U64(test, slow_run(true), ended);
    CHECK(test, uistreamkit.units_noted > 0 && !uistreamkit.wrong);
    if (uikit_view_of() == NULL) return;
    CHECK_EQ_MEM(test, uikit_view_of(), sizeof before, &before, sizeof before);
    CHECK_EQ_MEM(test, cli->answer, sizeof first_answer, first_answer, sizeof first_answer);
}

CTEST_SUITE("uistream_note",
            {"the_fifth_line_is_the_fifth_stored_action_over_a_held_push",
             t_the_fifth_line_is_the_fifth_stored_action_over_a_held_push},
            {"each_connection_counts_from_one", t_each_connection_counts_from_one},
            {"a_new_client_in_the_same_slot_counts_from_one", t_a_new_client_in_the_same_slot_counts_from_one},
            {"without_the_call_nothing_is_kept", t_without_the_call_nothing_is_kept},
            {"a_line_that_is_not_taken_is_not_noted", t_a_line_that_is_not_taken_is_not_noted},
            {"what_a_close_cuts_off_is_not_noted", t_what_a_close_cuts_off_is_not_noted},
            {"a_unit_is_noted_whole_when_its_last_byte_left", t_a_unit_is_noted_whole_when_its_last_byte_left},
            {"a_wide_unit_stays_whole_beside_a_full_queue", t_a_wide_unit_stays_whole_beside_a_full_queue},
            {"too_many_small_units_wait_like_a_full_queue", t_too_many_small_units_wait_like_a_full_queue},
            {"notes_change_neither_the_bytes_nor_the_end", t_notes_change_neither_the_bytes_nor_the_end})
