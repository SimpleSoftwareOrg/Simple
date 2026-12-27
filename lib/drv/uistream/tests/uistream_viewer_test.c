#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/uistream/tests/uistreamkit.h"

enum { UNIT = 8, SETTLE_MS = 600, FIRST_VIEWER = 1, LOCAL_LOW = 1 << 29, UNDECLARED = 4000, OTHER_START = 77 };

enum { START_BYTE = 4, SENT_BYTE = 8, LINE_BYTES = 7, STEPS = 600, CHANGE_MS = 60, LAST_VIEWER = LOCAL_LOW - 1 };

typedef struct named {
    uistream_who who[UI_MAX_CONN];
    uint32_t asked;
    uint32_t crowded;
    uint32_t crowd_at;
    uint64_t change_ms;
    uistream_who next;
} named;

typedef struct filler_line {
    ui_action head;
    char line[8];
} filler_line;

static named names;
static unsigned char first_answer[HOSTSIM_UNIX_ANS_BYTES];

static void crowd(named *all) {
    static const filler_line filler = {.head = {.bytes = LINE_BYTES}, .line = "{\"n\":0}"};
    evhost_input input = {.system = uikit_driver.config.kinds.system, .kind = STREAM_UI_ACTION, .payload = &filler,
                          .len = UI_ACTION_BYTES + LINE_BYTES};
    while (all->crowded < STEPS && evhost_push(uikit_driver.config.host, &input) == EVHOST_OK) all->crowded++;
}

static uistream_who name_of(void *context, uint32_t slot) {
    named *all = context;
    all->asked++;
    if (all->crowd_at == slot && uikit_driver.slots[slot].conn == 0) crowd(all);
    if (all->change_ms != 0 && hostsim_now(&uikit_sim) >= all->change_ms) return all->next;
    return all->who[slot];
}

static void name_all(uistream_who who) {
    for (uint32_t slot = 0; slot < UI_MAX_CONN; slot++) names.who[slot] = who;
}

static bool start_with(bool call, uistream_who who) {
    memset(&names, 0, sizeof names);
    names.crowd_at = UI_MAX_CONN;
    name_all(who);
    if (!uistreamkit_start(UNIT)) return false;
    if (call) uikit_driver.config.viewer = (uistream_viewer){.context = &names, .person = name_of};
    return true;
}

static bool start_as(uint32_t person) {
    return start_with(true, (uistream_who){.person = person, .how = UI_HOW_SETTINGS});
}

static stream_view seen(void) {
    const stream_view *view = uikit_view_of();
    return view == NULL ? (stream_view){.closed = UINT64_MAX} : *view;
}

static void t_a_named_window_stores_a_viewer_in_place_of_opened(ctest_t *test) {
    stream_view view;
    CHECK(test, start_with(true, (uistream_who){.person = 7, .session = 9, .how = UI_HOW_OUTSIDE}));
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    view = seen();
    CHECK_EQ_U64(test, view.opened, 0);
    CHECK_EQ_U64(test, view.viewers, 1);
    CHECK_EQ_U64(test, view.last_viewer.person, 7);
    CHECK_EQ_U64(test, view.last_viewer.session, 9);
    CHECK_EQ_U64(test, view.last_viewer.how, UI_HOW_OUTSIDE);
    CHECK_EQ_U64(test, view.last_viewer.way, UI_WAY_LOCAL);
    CHECK_EQ_U64(test, view.last_viewer.slot, 0);
    CHECK_EQ_U64(test, view.last_viewer.spare_byte, 0);
    CHECK_EQ_U64(test, view.last_viewer.spare_word, 0);
    CHECK_EQ_U64(test, view.last_viewer.conn & UINT32_MAX, LOCAL_LOW + FIRST_VIEWER);
    CHECK_EQ_U64(test, view.last_viewer.conn >> 32, uikit_driver.starts);
}

static void t_an_action_follows_its_viewer(ctest_t *test) {
    stream_view view;
    CHECK(test, start_as(3));
    (void)uistreamkit_client(10, "{\"n\":1}\n");
    CHECK(test, uistreamkit_go(SETTLE_MS));
    view = seen();
    CHECK_EQ_I64(test, view.count, 1);
    CHECK_EQ_U64(test, view.actions_before, 0);
    CHECK_EQ_U64(test, view.last_action_conn, view.last_viewer.conn);
    CHECK_EQ_U64(test, view.last_action_conn & UINT32_MAX, LOCAL_LOW + FIRST_VIEWER);
}

static void t_each_connection_has_one_first_event_and_a_number_of_its_own(ctest_t *test) {
    CHECK(test, start_as(3));
    names.who[1] = (uistream_who){.person = 0};
    for (uint64_t index = 1; index <= 3; index++) (void)uistreamkit_client(index * 60, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().viewers, 2);
    CHECK_EQ_U64(test, seen().opened, 1);
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 0)->conn & UINT32_MAX, LOCAL_LOW + 1);
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 1)->conn & UINT32_MAX, 0);
    CHECK_EQ_U64(test, uistream_slot_of(&uikit_driver, 2)->conn & UINT32_MAX, LOCAL_LOW + 2);
}

static uint64_t scripted(bool call) {
    uint32_t client;
    if (!start_with(call, (uistream_who){.person = 0})) return 0;
    client = uistreamkit_client(10, "{\"n\":1}\n{\"n\":2}\n");
    (void)uistreamkit_more(client, 300, "{\"n\":3}\n\n");
    if (!uistreamkit_go(1000) || !hostsim_unix_settled(&uikit_unix, client)) return 0;
    return hostsim_unix_client_of(&uikit_unix, client)->closed_ms;
}

static void t_without_the_call_nothing_changes(ctest_t *test) {
    stream_view before;
    uint64_t ended = scripted(false);
    const hostsim_unix_client *cli = hostsim_unix_client_of(&uikit_unix, 1);
    CHECK(test, ended > 0 && cli != NULL);
    if (cli == NULL) return;
    before = seen();
    memcpy(first_answer, cli->answer, sizeof first_answer);
    CHECK_EQ_U64(test, before.opened, 1);
    CHECK_EQ_U64(test, before.viewers, 0);
    CHECK_EQ_U64(test, before.last_action_conn & UINT32_MAX, 0);
    CHECK_EQ_U64(test, scripted(true), ended);
    CHECK(test, names.asked > 0);
    CHECK_EQ_MEM(test, uikit_view_of(), sizeof before, &before, sizeof before);
    CHECK_EQ_MEM(test, cli->answer, sizeof first_answer, first_answer, sizeof first_answer);
}

static void t_without_the_call_the_stored_bytes_are_the_old_ones(ctest_t *test) {
    unsigned char opened[UI_OPENED_BYTES] = {[0] = 1, [8] = 1};
    unsigned char closed[UI_CLOSED_BYTES] = {[0] = 1, [16] = 1, [20] = 7};
    uint64_t sent;
    CHECK(test, start_with(false, (uistream_who){.person = 0}));
    (void)uistreamkit_client(10, NULL);
    (void)uistreamkit_more(uistreamkit_client(100, NULL), 300, "\n");
    CHECK(test, uistreamkit_go(SETTLE_MS));
    sent = uistreamkit_delivered(2);
    CHECK(test, uikit_driver.starts > 0 && uikit_driver.starts <= UINT8_MAX && sent > 0 && sent <= UINT8_MAX);
    opened[START_BYTE] = uikit_driver.starts & UINT8_MAX;
    closed[START_BYTE] = uikit_driver.starts & UINT8_MAX;
    closed[SENT_BYTE] = sent & UINT8_MAX;
    CHECK_EQ_U64(test, seen().closed, 1);
    CHECK_EQ_MEM(test, &uikit_view_of()->last_opened, sizeof opened, opened, sizeof opened);
    CHECK_EQ_MEM(test, &uikit_view_of()->last_closed, sizeof closed, closed, sizeof closed);
}

static void t_a_viewer_that_had_to_wait_is_stored_once(ctest_t *test) {
    CHECK(test, start_as(3));
    names.crowd_at = 1;
    (void)uistreamkit_client(10, NULL);
    (void)uistreamkit_client(300, "{\"n\":3}\n");
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK(test, names.crowded > 0 && names.crowded < STEPS);
    CHECK_EQ_U64(test, uikit_driver.inlet.held_kind, STREAM_UI_VIEWER);
    CHECK(test, !uikit_driver.inlet.holding);
    CHECK_EQ_U64(test, seen().viewers, 2);
    CHECK_EQ_U64(test, seen().opened, 0);
    CHECK_EQ_U64(test, seen().last_viewer.slot, 1);
    CHECK_EQ_U64(test, seen().last_viewer.conn, uistream_slot_of(&uikit_driver, 1)->conn);
    CHECK_EQ_U64(test, seen().last_action_conn, seen().last_viewer.conn);
    CHECK_EQ_I64(test, seen().count, names.crowded + 1);
}

static void t_the_counter_never_reaches_the_way(ctest_t *test) {
    CHECK(test, start_as(3));
    uikit_driver.viewers = LAST_VIEWER - 1;
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().last_viewer.conn & UINT32_MAX, LOCAL_LOW + LAST_VIEWER);
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().last_viewer.conn & UINT32_MAX, LOCAL_LOW + FIRST_VIEWER);
}

static void expect_change(ctest_t *test, uistream_who next, uint64_t reason) {
    uint32_t client;
    CHECK(test, start_with(true, (uistream_who){.person = 3, .session = 5, .how = UI_HOW_OUTSIDE}));
    client = uistreamkit_client(10, "{\"n\":1}\n");
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().closed, 0);
    CHECK(test, uistreamkit_more(client, CHANGE_MS, "{\"n\":2}\n"));
    names.next = next;
    names.change_ms = hostsim_now(&uikit_sim) + CHANGE_MS;
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK(test, hostsim_unix_settled(&uikit_unix, client));
    CHECK_EQ_U64(test, seen().closed, 1);
    CHECK_EQ_U64(test, seen().last_reason, reason);
    CHECK_EQ_I64(test, seen().count, 1);
}

static void t_a_sign_in_that_ended_closes_with_ten(ctest_t *test) {
    expect_change(test, (uistream_who){.person = 0}, UI_CLOSED_SIGNIN_ENDED);
}

static void t_another_person_session_or_how_closes_with_thirteen(ctest_t *test) {
    expect_change(test, (uistream_who){.person = 4, .session = 5, .how = UI_HOW_OUTSIDE}, UI_CLOSED_OTHER_SIGNIN);
    expect_change(test, (uistream_who){.person = 3, .session = 6, .how = UI_HOW_OUTSIDE}, UI_CLOSED_OTHER_SIGNIN);
    expect_change(test, (uistream_who){.person = 3, .session = 5, .how = UI_HOW_SESSION}, UI_CLOSED_OTHER_SIGNIN);
}

static void t_the_next_connection_has_the_new_person(ctest_t *test) {
    CHECK(test, start_as(3));
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    name_all((uistream_who){.person = 4, .how = UI_HOW_SETTINGS});
    CHECK(test, uistreamkit_go(SETTLE_MS));
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().closed, 1);
    CHECK_EQ_U64(test, seen().viewers, 2);
    CHECK_EQ_U64(test, seen().last_viewer.person, 4);
    CHECK_EQ_U64(test, seen().last_viewer.conn & UINT32_MAX, LOCAL_LOW + 2);
}

static void t_a_window_without_a_person_that_gets_one_closes(ctest_t *test) {
    CHECK(test, start_as(0));
    (void)uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().opened, 1);
    name_all((uistream_who){.person = 4, .how = UI_HOW_SETTINGS});
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, seen().last_reason, UI_CLOSED_OTHER_SIGNIN);
}

static void t_a_person_known_in_no_known_way_is_nobody(ctest_t *test) {
    const uint32_t wrong[] = {0, UI_HOW_SESSION + 1};
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, start_with(true, (uistream_who){.person = 3, .how = wrong[index]}));
        (void)uistreamkit_client(10, NULL);
        CHECK(test, uistreamkit_go(SETTLE_MS));
        CHECK_EQ_U64(test, seen().opened, 1);
        CHECK_EQ_U64(test, seen().viewers, 0);
        CHECK_EQ_U64(test, seen().closed, 0);
    }
}

static void t_an_event_file_that_was_opened_again_closes_with_five(ctest_t *test) {
    uint32_t client;
    CHECK(test, start_as(3));
    client = uistreamkit_client(10, NULL);
    CHECK(test, uistreamkit_go(SETTLE_MS));
    uikit_driver.starts = OTHER_START;
    CHECK(test, uistreamkit_go(SETTLE_MS));
    CHECK(test, hostsim_unix_settled(&uikit_unix, client));
    CHECK_EQ_U64(test, seen().last_reason, UI_CLOSED_SERVER_STOP);
    CHECK_EQ_U64(test, seen().closed, 1);
}

static void t_a_viewer_that_is_not_taken_is_never_an_opened(ctest_t *test) {
    CHECK(test, start_as(3));
    uikit_driver.config.kinds.viewer = UNDECLARED;
    (void)uistreamkit_client(10, NULL);
    CHECK(test, !uistreamkit_go(SETTLE_MS));
    CHECK_EQ_U64(test, uikit_kinds_in_file(STREAM_UI_OPENED), 0);
    CHECK_EQ_U64(test, uikit_kinds_in_file(STREAM_UI_VIEWER), 0);
}

CTEST_SUITE("uistream_viewer",
            {"a_named_window_stores_a_viewer_in_place_of_opened", t_a_named_window_stores_a_viewer_in_place_of_opened},
            {"an_action_follows_its_viewer", t_an_action_follows_its_viewer},
            {"each_connection_has_one_first_event_and_a_number_of_its_own",
             t_each_connection_has_one_first_event_and_a_number_of_its_own},
            {"without_the_call_nothing_changes", t_without_the_call_nothing_changes},
            {"without_the_call_the_stored_bytes_are_the_old_ones", t_without_the_call_the_stored_bytes_are_the_old_ones},
            {"a_viewer_that_had_to_wait_is_stored_once", t_a_viewer_that_had_to_wait_is_stored_once},
            {"the_counter_never_reaches_the_way", t_the_counter_never_reaches_the_way},
            {"a_sign_in_that_ended_closes_with_ten", t_a_sign_in_that_ended_closes_with_ten},
            {"another_person_session_or_how_closes_with_thirteen", t_another_person_session_or_how_closes_with_thirteen},
            {"the_next_connection_has_the_new_person", t_the_next_connection_has_the_new_person},
            {"a_window_without_a_person_that_gets_one_closes", t_a_window_without_a_person_that_gets_one_closes},
            {"a_person_known_in_no_known_way_is_nobody", t_a_person_known_in_no_known_way_is_nobody},
            {"an_event_file_that_was_opened_again_closes_with_five", t_an_event_file_that_was_opened_again_closes_with_five},
            {"a_viewer_that_is_not_taken_is_never_an_opened", t_a_viewer_that_is_not_taken_is_never_an_opened})
