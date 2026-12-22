#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/stream.h"
#include "lib/view/uiscreens/tests/uilook.h"

enum { POINTS_MOST = 64, RUN_MS = 2000, CRASH_RUN_MS = 1500, LATE_MS = 1000 };

static const char *const three[] = {"{\"n\":1}", "{\"n\":2}", "{\"n\":3}"};

static uilook_room look_room;
static uiscreens screens;
static char pad_room[UILOOK_PAD_ROOM];
static char want_room[UISCREENS_UNIT_ROOM];
static core_buf_t want;

static a2ui_view_rc_t view_render(const uiscreens_draw *draw) {
    stream_view view;
    uilook_state state;
    if (draw == NULL || draw->state == NULL || draw->bytes != sizeof view) return A2UI_VIEW_BAD_ARG;
    memcpy(&view, draw->state, sizeof view);
    memset(&state, 0, sizeof state);
    state.count = view.count;
    state.twice = view.twice;
    if (view.pad > 0u) state.pad = uilook_pad(pad_room, view.pad, view.count);
    return uilook_draw(&state, draw);
}

static const uiscreens_look view_look = {.render = view_render};

static void glue_next(uistream_ask *ask) {
    uiscreens_out out = {.bytes = ask->unit, .cap = ask->unit_cap, .room = ask->room};
    uiscreens_rc said = uiscreens_next(&screens, ask->slot, &out);
    ask->said = said == UISCREENS_UNIT ? UISTREAM_UNIT : said == UISCREENS_ROOM ? UISTREAM_ROOM : UISTREAM_NONE;
    ask->unit_len = out.len;
}

static void glue_ask(void *context, uistream_ask *ask) {
    (void)context;
    if (ask->verb == UISTREAM_REFRESH) uiscreens_refresh(&screens, ask->state, ask->bytes);
    if (ask->verb == UISTREAM_NEXT) glue_next(ask);
    if (ask->verb == UISTREAM_RESET) uiscreens_reset(&screens, ask->slot);
    if (ask->verb == UISTREAM_SKIPPED) ask->skipped = uiscreens_skipped(&screens, ask->slot);
}

static const uistream_screens_ops glue_ops = {.ask = glue_ask};

static bool start(uint32_t pad, uint32_t twice) {
    stream_setup setup = {.screens = {.context = NULL, .ops = &glue_ops}, .pad = pad, .twice = twice};
    (void)core_buf_init(&want, want_room, sizeof want_room);
    if (!uilook_init(&look_room, &screens, &view_look, 1)) return false;
    return uikit_init(&setup) && uikit_start() == HOSTSIM_RUNNING;
}

static uint32_t three_lines(void) {
    uint64_t now = hostsim_now(&uikit_sim);
    uint32_t client = hostsim_unix_client_at(&uikit_unix, now + 10, NULL, 0);
    (void)hostsim_unix_client_more(&uikit_unix, client, now + 300, (hostsim_unix_span){"{\"n\":1}\n", 8});
    (void)hostsim_unix_client_more(&uikit_unix, client, now + 600, (hostsim_unix_span){"{\"n\":2}\n", 8});
    (void)hostsim_unix_client_more(&uikit_unix, client, now + 900, (hostsim_unix_span){"{\"n\":3}\n", 8});
    (void)hostsim_unix_client_end(&uikit_unix, client, now + 1200);
    return client;
}

static uint32_t short_client(void) {
    uint64_t now = hostsim_now(&uikit_sim);
    uint32_t client = hostsim_unix_client_at(&uikit_unix, now + 10, NULL, 0);
    (void)hostsim_unix_client_end(&uikit_unix, client, now + 300);
    return client;
}

static void expect_answer(ctest_t *test, uint32_t client) {
    const hostsim_unix_client *cli = hostsim_unix_client_of(&uikit_unix, client);
    core_str_t bytes = core_buf_str(&want);
    CHECK(test, cli != NULL);
    if (cli == NULL) return;
    CHECK_EQ_MEM(test, cli->answer, cli->answer_len, bytes.ptr, bytes.len);
}

static void t_three_lines_get_the_screens_in_order(ctest_t *test) {
    uint32_t client;
    const stream_view *view;
    CHECK(test, start(0, 0));
    client = three_lines();
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, RUN_MS), HOSTSIM_RUNNING);
    uilook_full(&want, 0);
    uilook_diff(&want, 1);
    uilook_diff(&want, 2);
    uilook_diff(&want, 3);
    expect_answer(test, client);
    view = uikit_view_of();
    CHECK(test, view != NULL && view->last_sent == core_buf_len(&want));
}

static void t_event_file_replays_the_same(ctest_t *test) {
    const stream_view *view;
    CHECK(test, start(0, 0));
    (void)three_lines();
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, RUN_MS), HOSTSIM_RUNNING);
    view = uikit_view_of();
    CHECK(test, view != NULL && view->opened == 1 && view->closed == 1 && view->count == 3);
    CHECK_EQ_I64(test, hostsim_stop(&uikit_sim), ROOT_EXIT_OK);
    CHECK(test, uikit_actions_are(three, 3));
    CHECK(test, uikit_replays_same());
}

static void t_second_connection_gets_latest_full(ctest_t *test) {
    uint32_t client;
    CHECK(test, start(0, 0));
    (void)three_lines();
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, RUN_MS), HOSTSIM_RUNNING);
    client = short_client();
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, LATE_MS), HOSTSIM_RUNNING);
    uilook_full(&want, 3);
    expect_answer(test, client);
}

static void t_oversized_screen_skipped_and_counted(ctest_t *test) {
    uint32_t client;
    const stream_view *view;
    CHECK(test, start(UILOOK_PAD_MAX, 1));
    client = short_client();
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, LATE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_unix_client_of(&uikit_unix, client)->answer_len, 0);
    view = uikit_view_of();
    CHECK(test, view != NULL);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->closed, 1);
    CHECK_EQ_U64(test, view->last_reason, UI_CLOSED_PEER_GONE);
    CHECK_EQ_U64(test, view->last_skipped, 1);
}

static void t_stop_with_open_client_writes_no_close(ctest_t *test) {
    uint32_t client;
    CHECK(test, start(0, 0));
    client = hostsim_unix_client_at(&uikit_unix, hostsim_now(&uikit_sim) + 10, NULL, 0);
    CHECK_EQ_I64(test, hostsim_run_for(&uikit_sim, LATE_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_stop(&uikit_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, uikit_kinds_in_file(STREAM_UI_OPENED), 1);
    CHECK_EQ_U64(test, uikit_kinds_in_file(STREAM_UI_CLOSED), 0);
    uikit_crashed();
    CHECK(test, hostsim_unix_settled(&uikit_unix, client));
    CHECK(test, uikit_unix.stale_socket && !uikit_unix.listening);
    CHECK_EQ_I64(test, uikit_start(), HOSTSIM_RUNNING);
    CHECK(test, uikit_unix.listening && !uikit_unix.stale_socket);
}

static uint64_t points_of_three_lines(void) {
    uint64_t before;
    if (!start(0, 0)) return 0;
    before = simfs_steps(&uikit_sim.data_fs);
    (void)three_lines();
    if (hostsim_run_for(&uikit_sim, CRASH_RUN_MS) != HOSTSIM_RUNNING) return 0;
    return simfs_steps(&uikit_sim.data_fs) - before;
}

static int32_t crash_at(uint64_t point, uint32_t *client) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = point};
    int32_t code;
    if (!start(0, 0) || !hostsim_fault(&uikit_sim, HOSTSIM_PLACE_DATA, &fault)) return ROOT_EXIT_FAILED;
    *client = three_lines();
    code = hostsim_run_for(&uikit_sim, CRASH_RUN_MS);
    if (code != HOSTSIM_CRASHED) return code;
    uikit_crashed();
    code = uikit_start();
    if (code == HOSTSIM_RUNNING) code = hostsim_run_for(&uikit_sim, CRASH_RUN_MS);
    return code;
}

static void check_point(ctest_t *test, uint64_t point) {
    uint32_t client = 0;
    CHECK_EQ_I64(test, crash_at(point, &client), HOSTSIM_RUNNING);
    CHECK(test, hostsim_unix_settled(&uikit_unix, client));
    CHECK_EQ_I64(test, hostsim_stop(&uikit_sim), ROOT_EXIT_OK);
    for (uint32_t index = 0; index < 3; index++) CHECK(test, uikit_lines_in_file(three[index]) <= 1);
    CHECK(test, uikit_kinds_in_file(STREAM_UI_ACTION) <= 3);
    CHECK(test, uikit_replays_same());
}

static void t_crash_at_every_write_point_never_pushes_a_line_twice(ctest_t *test) {
    uint64_t points = points_of_three_lines();
    CHECK(test, points > 0 && points <= POINTS_MOST);
    for (uint64_t point = 1; point <= points && point <= POINTS_MOST; point++) check_point(test, point);
}

CTEST_SUITE("hostsim_stream",
            {"three_lines_get_the_screens_in_order", t_three_lines_get_the_screens_in_order},
            {"event_file_replays_the_same", t_event_file_replays_the_same},
            {"second_connection_gets_latest_full", t_second_connection_gets_latest_full},
            {"oversized_screen_skipped_and_counted", t_oversized_screen_skipped_and_counted},
            {"stop_with_open_client_writes_no_close", t_stop_with_open_client_writes_no_close},
            {"crash_at_every_write_point_never_pushes_a_line_twice",
             t_crash_at_every_write_point_never_pushes_a_line_twice})
