#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/uistream/src/uistream_internal.h"
#include "lib/sim/hostsim/tests/stream.h"

enum { SMALL_UNIT = 8, BIG_UNIT = 20000, LINE_ROOM = 16400, LINES = 8, ROUNDS = 14, DRAIN = 512 };

typedef struct fake_screens {
    uint64_t gen;
    uint64_t given[UI_MAX_CONN];
    uint32_t unit_len;
    uint32_t skipped;
} fake_screens;

static fake_screens fake;
static char line_room[LINE_ROOM];

static const char *const three[] = {"{\"n\":1}", "{\"n\":2}", "{\"n\":3}"};

static void fake_next(fake_screens *screens, uistream_ask *ask) {
    ask->said = UISTREAM_NONE;
    ask->unit_len = 0;
    if (screens->gen == 0 || screens->given[ask->slot] == screens->gen) return;
    if (screens->unit_len > ask->room) {
        ask->said = UISTREAM_ROOM;
        return;
    }
    memset(ask->unit, 'u', screens->unit_len - 1u);
    ask->unit[screens->unit_len - 1u] = '\n';
    ask->unit_len = screens->unit_len;
    ask->said = UISTREAM_UNIT;
    screens->given[ask->slot] = screens->gen;
}

static void fake_ask(void *context, uistream_ask *ask) {
    fake_screens *screens = context;
    if (ask->verb == UISTREAM_REFRESH) screens->gen++;
    if (ask->verb == UISTREAM_NEXT) fake_next(screens, ask);
    if (ask->verb == UISTREAM_RESET) screens->given[ask->slot] = 0;
    if (ask->verb == UISTREAM_SKIPPED) ask->skipped = screens->skipped;
}

static const uistream_screens_ops fake_ops = {.ask = fake_ask};

static bool start(uint32_t unit_len) {
    stream_setup setup = {.screens = {.context = &fake, .ops = &fake_ops}};
    memset(&fake, 0, sizeof fake);
    fake.unit_len = unit_len;
    return uikit_init(&setup) && uikit_start() == HOSTSIM_RUNNING;
}

static uint64_t later(uint64_t offset) {
    return hostsim_now(&uikit_sim) + offset;
}

static uint32_t client_with(uint64_t offset, const void *bytes, uint32_t len) {
    return hostsim_unix_client_at(&uikit_unix, later(offset), bytes, len);
}

static bool line_at(uint32_t client, uint64_t offset, const char *line) {
    hostsim_unix_span span = {.ptr = line, .len = strlen(line) & UINT32_MAX};
    return hostsim_unix_client_more(&uikit_unix, client, later(offset), span);
}

static uint32_t eight_lines(void) {
    uint32_t client = client_with(10, "{\"n\":1}\n", 8);
    for (uint64_t index = 1; index < LINES; index++) (void)line_at(client, index * 1000, "{\"n\":9}\n");
    return client;
}

static const stream_view *closed_view(ctest_t *test, uint32_t client) {
    const stream_view *view = uikit_view_of();
    CHECK(test, view != NULL && hostsim_unix_settled(&uikit_unix, client));
    if (view != NULL) CHECK_EQ_U64(test, view->closed, 1);
    return view;
}

static void t_three_lines_become_three_actions_in_order(ctest_t *test) {
    uint32_t client;
    const stream_view *view;
    const hostsim_unix_client *cli;
    CHECK(test, start(SMALL_UNIT));
    client = client_with(10, NULL, 0);
    CHECK(test, line_at(client, 300, "{\"n\":1}\n") && line_at(client, 600, "{\"n\":2}\n"));
    CHECK(test, line_at(client, 900, "{\"n\":3}\n") && hostsim_unix_client_end(&uikit_unix, client, later(1210)));
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 2000), HOSTSIM_RUNNING);
    view = closed_view(test, client);
    cli = hostsim_unix_client_of(&uikit_unix, client);
    if (view == NULL || cli == NULL) return;
    CHECK_EQ_I64(test, view->count, 3);
    CHECK_EQ_U64(test, view->opened, 1);
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_PEER_GONE);
    CHECK_EQ_U64(test, view->last_drop, 0);
    CHECK_EQ_U64(test, view->last_sent, cli->answer_len);
    CHECK_EQ_U64(test, cli->answer_len % SMALL_UNIT, 0);
    CHECK_EQ_I64(test, hostsim_stop(&uikit_sim), ROOT_EXIT_OK);
    CHECK(test, uikit_actions_are(three, 3));
    CHECK(test, uikit_replays_same());
}

static void t_empty_line_closes_as_bad_frame(ctest_t *test) {
    const stream_view *view;
    uint32_t client;
    CHECK(test, start(SMALL_UNIT));
    client = client_with(10, "\n", 1);
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 1000), HOSTSIM_RUNNING);
    view = closed_view(test, client);
    if (view == NULL) return;
    CHECK_EQ_I64(test, view->count, 0);
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_BAD_FRAME);
    CHECK_EQ_U64(test, view->last_drop, 1);
}

static void t_line_with_no_newline_closes_as_too_long(ctest_t *test) {
    const stream_view *view;
    uint32_t client;
    CHECK(test, start(SMALL_UNIT));
    memset(line_room, 'x', UISTREAM_READ_BYTES);
    client = client_with(10, line_room, UISTREAM_READ_BYTES);
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 1000), HOSTSIM_RUNNING);
    view = closed_view(test, client);
    if (view == NULL) return;
    CHECK_EQ_I64(test, view->count, 0);
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_LINE_TOO_LONG);
    CHECK_EQ_U64(test, view->last_drop, UI_DROP_MAX);
}

static void t_longest_line_is_one_action(ctest_t *test) {
    const stream_view *view;
    uint32_t client;
    CHECK(test, start(SMALL_UNIT));
    memset(line_room, 'x', UI_LINE_MAX);
    line_room[UI_LINE_MAX] = '\n';
    client = client_with(10, line_room, UI_LINE_MAX + 1);
    CHECK(test, hostsim_unix_client_end(&uikit_unix, client, later(500)));
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 1000), HOSTSIM_RUNNING);
    view = closed_view(test, client);
    if (view == NULL) return;
    CHECK_EQ_I64(test, view->count, 1);
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_PEER_GONE);
    CHECK_EQ_U64(test, view->last_drop, 0);
    CHECK_EQ_I64(test, hostsim_stop(&uikit_sim), ROOT_EXIT_OK);
    line_room[UI_LINE_MAX] = '\0';
    CHECK_EQ_U64(test, uikit_lines_in_file(line_room), 1);
}

static uint32_t five_clients(void) {
    uint32_t first = client_with(10, NULL, 0);
    for (uint64_t index = 2; index <= 5; index++) (void)client_with(index * 10, NULL, 0);
    return first;
}

static void expect_fifth_accepted(ctest_t *test) {
    const stream_view *view;
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 700), HOSTSIM_RUNNING);
    view = uikit_view_of();
    CHECK(test, view != NULL && view->opened == 5 && view->closed == 1);
    CHECK(test, hostsim_unix_client_of(&uikit_unix, 5)->accepted);
}

static void t_fifth_client_waits_for_a_free_slot(ctest_t *test) {
    const stream_view *view;
    uint32_t first;
    CHECK(test, start(SMALL_UNIT));
    first = five_clients();
    CHECK(test, hostsim_unix_client_end(&uikit_unix, first, later(500)));
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 300), HOSTSIM_RUNNING);
    view = uikit_view_of();
    CHECK(test, view != NULL && view->opened == 4);
    CHECK(test, !hostsim_unix_client_of(&uikit_unix, 5)->accepted);
    expect_fifth_accepted(test);
}

static void t_reset_closes_as_peer_gone(ctest_t *test) {
    const stream_view *view;
    uint32_t client;
    CHECK(test, start(SMALL_UNIT));
    client = client_with(10, NULL, 0);
    CHECK(test, hostsim_unix_client_reset(&uikit_unix, client, later(300)));
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 1000), HOSTSIM_RUNNING);
    view = closed_view(test, client);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_PEER_GONE);
}

static void t_non_reader_closes_as_stalled(ctest_t *test) {
    const stream_view *view;
    uint32_t client;
    CHECK(test, start(BIG_UNIT));
    client = eight_lines();
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 5000), HOSTSIM_RUNNING);
    CHECK(test, uistream_slot_of(&uikit_driver, 0)->phase == UISTREAM_OPEN);
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 0)->stale, 1);
    view = uikit_view_of();
    CHECK(test, view != NULL && view->closed == 0);
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 7000), HOSTSIM_RUNNING);
    view = closed_view(test, client);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_STALLED_WRITE);
    CHECK_EQ_U64(test, view->last_sent, HOSTSIM_UNIX_ANS_BYTES);
    CHECK_EQ_U64(test, hostsim_unix_client_of(&uikit_unix, client)->answer_len, HOSTSIM_UNIX_ANS_BYTES);
}

static void t_slow_reader_closes_as_stale(ctest_t *test) {
    const stream_view *view;
    const hostsim_unix_client *cli;
    uint32_t client;
    CHECK(test, start(BIG_UNIT));
    client = eight_lines();
    for (uint32_t round = 0; round < ROUNDS; round++) {
        CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 5000), HOSTSIM_RUNNING);
        (void)hostsim_unix_client_drain(&uikit_unix, client, DRAIN);
    }
    view = closed_view(test, client);
    cli = hostsim_unix_client_of(&uikit_unix, client);
    if (view == NULL || cli == NULL) return;
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_STALE_TIMEOUT);
    CHECK_EQ_U64(test, view->last_sent, cli->drained + cli->answer_len);
}

static void t_skipped_above_255_tells_255(ctest_t *test) {
    static const uint32_t counts[] = {256u, 513u};
    for (size_t index = 0; index < sizeof counts / sizeof counts[0]; index++) {
        const stream_view *view;
        uint32_t client;
        CHECK(test, start(SMALL_UNIT));
        fake.skipped = counts[index];
        client = client_with(10, "\n", 1);
        CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 1000), HOSTSIM_RUNNING);
        view = closed_view(test, client);
        if (view != NULL) CHECK_EQ_U64(test, view->last_skipped, UINT8_MAX);
    }
}

static void t_unknown_reason_tells_stale_timeout(ctest_t *test) {
    static const uint32_t reasons[] = {UI_CLOSED_STALE_TIMEOUT + 1u, 256u};
    for (size_t index = 0; index < sizeof reasons / sizeof reasons[0]; index++) {
        const stream_view *view;
        uint32_t client;
        CHECK(test, start(SMALL_UNIT));
        client = client_with(10, NULL, 0);
        CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 200), HOSTSIM_RUNNING);
        uistream_close(&uikit_driver, 0, reasons[index]);
        CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, 200), HOSTSIM_RUNNING);
        view = closed_view(test, client);
        if (view != NULL) CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_STALE_TIMEOUT);
    }
}

CTEST_SUITE("uistream_flow",
            {"three_lines_become_three_actions_in_order", t_three_lines_become_three_actions_in_order},
            {"empty_line_closes_as_bad_frame", t_empty_line_closes_as_bad_frame},
            {"line_with_no_newline_closes_as_too_long", t_line_with_no_newline_closes_as_too_long},
            {"longest_line_is_one_action", t_longest_line_is_one_action},
            {"fifth_client_waits_for_a_free_slot", t_fifth_client_waits_for_a_free_slot},
            {"reset_closes_as_peer_gone", t_reset_closes_as_peer_gone},
            {"non_reader_closes_as_stalled", t_non_reader_closes_as_stalled},
            {"slow_reader_closes_as_stale", t_slow_reader_closes_as_stale},
            {"skipped_above_255_tells_255", t_skipped_above_255_tells_255},
            {"unknown_reason_tells_stale_timeout", t_unknown_reason_tells_stale_timeout})
