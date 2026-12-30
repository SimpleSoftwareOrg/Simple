#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_status/knowhow_status.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 1048576, HOUSE_NUMBER = 6, CONN = 77 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static knowhow_tally_state tally_state;
static knowhow_tally_saw staged;
static evtest_kit kit;
static bool opened;

static const ev_instance instances[] = {
    {.module = &knowhow_tally_module, .state = &tally_state, .state_bytes = sizeof tally_state},
    {.module = &knowhow_status_module},
};

static const ev_subsystem subsystems[] = {
    {.name = "knowhow", .catalog = &knowhow_catalog, .instances = instances, .instance_count = 2},
};

static bool seat(void) {
    uint16_t count = evplan_instance_count(&kit.bench.plan, 0);
    for (uint16_t number = 0; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit.bench.plan, 0, number);
        if (found == NULL) return false;
        found->view.system = HOUSE_NUMBER;
        if (found->module == &knowhow_status_module) kit.bench.instance = number;
    }
    return kit.bench.instance != EVPLAN_NONE;
}

static bool build(void) {
    evplan_args args = {.application = &kit.bench.application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = kit.bench.kinds, .kind_cap = EVTEST_MAX_KINDS, .refs = kit.bench.refs,
                                   .ref_cap = EVTEST_MAX_REFS, .instances = kit.bench.instances,
                                   .instance_cap = EVTEST_MAX_INSTANCES}};
    memset(&kit, 0, sizeof kit);
    kit.bench.config = (evtest_config){.system_name = "house", .area = area, .area_bytes = sizeof area,
                                       .system_number = HOUSE_NUMBER, .module = "knowhow.status"};
    kit.bench.system = (ev_system){.name = "house", .subsystems = subsystems, .subsystem_count = 1, .foreign = &house_foreign,
                                   .step_bytes = AREA_BYTES};
    kit.bench.systems[0] = &kit.bench.system;
    kit.bench.application = (ev_application){.name = "bench", .systems = kit.bench.systems, .system_count = 1};
    kit.bench.instance = EVPLAN_NONE;
    kit.bench.next_seq = 1;
    kit.extra = (evtest_kit_config){.journal = journal, .journal_bytes = sizeof journal};
    return evplan_build(&kit.bench.plan, &args, NULL) == EVPLAN_OK && seat();
}

static bool open_with(uint32_t each) {
    if (!opened) opened = build();
    if (!opened) return false;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    for (uint32_t place = 0; place < KNOWHOW_TALLY_KINDS; place++) staged.saw[place] = each + place;
    return evtest_kit_preset(&kit, "knowhow.tally", &staged, sizeof staged) == EVTEST_OK;
}

static evtest_rc ask(uint16_t tool, uint8_t caller) {
    static unsigned char sent[CALL_REQUEST_BYTES + 8];
    call_request request = {.ticket = {.conn = CONN, .person = 9, .tool = tool, .caller = caller},
                            .address = {.system = HOUSE_NUMBER, .slot = 1}, .args_bytes = 2};
    evtest_event event = {.kind = KNOWHOW_CALL_ASKED, .len = CALL_REQUEST_BYTES + 2, .payload = sent, .time_us = 1000,
                          .stored = true};
    memcpy(sent, &request, sizeof request);
    memcpy(sent + sizeof request, "{}", 2);
    return evtest_kit_deliver(&kit, &event);
}

static bool reply(bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    core_buf_t buffer;
    core_str_t text;
    if (evtest_output_count(&kit.bench) != 1u || !evtest_output(&kit.bench, 0, &head, &payload)) return false;
    if (head.kind != KNOWHOW_CALL_REPLY || head.len < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    text = core_buf_str(&buffer);
    rendered[text.len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

static void t_the_status_says_open_and_counts_what_arrived(ctest_t *test) {
    bool is_error = true;
    CHECK(test, open_with(1));
    CHECK_EQ_I64(test, ask(KNOWHOW_TOOL_STATUS, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&is_error));
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, rendered,
                 "The know-how base is open: create, update, get, list, search, history, restore, link, check, archive, require and read.\n"
                 "People facts received: 25\nCalendar facts received: 77\nStaff role facts received: 15 (roles are set with labour set_role)\n"
                 "Notification answers received: 3\nTexts stored: 16\n");
}

static void t_a_fresh_house_counts_nothing(ctest_t *test) {
    bool is_error = true;
    CHECK(test, open_with(0));
    memset(&staged, 0, sizeof staged);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "knowhow.tally", &staged, sizeof staged), EVTEST_OK);
    CHECK_EQ_I64(test, ask(KNOWHOW_TOOL_STATUS, CALL_CALLER_READER), EVTEST_OK);
    CHECK(test, reply(&is_error));
    CHECK(test, !is_error);
    CHECK(test, strstr(rendered, "People facts received: 0\n") != NULL);
    CHECK(test, strstr(rendered, "Texts stored: 0\n") != NULL);
}

static void t_another_tool_or_a_bad_caller_fails_politely(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with(1));
    CHECK_EQ_I64(test, ask(KNOWHOW_TOOL_COUNT, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&is_error));
    CHECK(test, is_error);
    CHECK_EQ_STR(test, rendered, "Failed: the know-how status is not available.");
    CHECK(test, open_with(1));
    CHECK_EQ_I64(test, ask(KNOWHOW_TOOL_STATUS, 0), EVTEST_OK);
    CHECK(test, reply(&is_error));
    CHECK(test, is_error);
}

static void t_the_article_tools_are_left_to_knowhow_ask(ctest_t *test) {
    bool is_error = false;
    for (uint16_t tool = KNOWHOW_TOOL_CREATE; tool <= KNOWHOW_TOOL_RESTORE; tool++) {
        CHECK(test, open_with(1));
        CHECK_EQ_I64(test, ask(tool, CALL_CALLER_PERSON), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
        CHECK(test, !reply(&is_error));
    }
}

static void t_a_worker_is_refused(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_with(1));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, ask(KNOWHOW_TOOL_STATUS, caller), EVTEST_OK);
        CHECK(test, reply(&is_error) && is_error);
        CHECK_EQ_STR(test, rendered, "Failed: the know-how status is not available.");
    }
}

CTEST_SUITE("knowhow_status",
            {"the_status_says_open_and_counts_what_arrived", t_the_status_says_open_and_counts_what_arrived},
            {"the_article_tools_are_left_to_knowhow_ask", t_the_article_tools_are_left_to_knowhow_ask},
            {"a_fresh_house_counts_nothing", t_a_fresh_house_counts_nothing},
            {"another_tool_or_a_bad_caller_fails_politely", t_another_tool_or_a_bad_caller_fails_politely},
            {"a_worker_is_refused", t_a_worker_is_refused})
