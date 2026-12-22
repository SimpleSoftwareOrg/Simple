#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_screen/tests/look_golden.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OUT_BYTES = 65536, SHORT_STATE = 7, DATA_MOST = 32768, SHARE_MOST = 3200, PATH_FILL = 240, ROWS_FULL = 8, FIRST_ISSUE = 99999900 };

enum { FILES = 3, ADDED = 120, REMOVED = 4, PULL = 812, TOTAL = 31, PASSED = 28, FILES_MOST = 64 };

typedef struct look_arena {
    a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
    a2ui_view_prop_t props[RUN_SCREEN_PROPS];
    a2ui_view_data_t data[RUN_SCREEN_DATA];
    char text[RUN_SCREEN_TEXT];
} look_arena;

static const char IDLE_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"status\":\"idle\",\"why\":\"No run yet: choose an issue and press Start.\",\"an"
    "swer\":\"\",\"listing\":\"Open issues listed: 0.\",\"issues\":[],\"result\":\"\",\"pull\":\"\",\"report\":\"\","
    "\"files\":[]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n";
static const char PREPARING_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"active\":true,\"stop"
    "ping\":false,\"asking\":false,\"status\":\"preparing, issue #576, 0 s, 0 tokens\",\"why\":\"Publish, Discard and"
    " Retry come when the run has ended. Stop works once the repository is cloned.\",\"answer\":\"\",\"listing\":\"Th"
    "e open issues come back here when the run has ended.\",\"issues\":[],\"result\":\"\",\"pull\":\"\",\"report\":\""
    "\",\"files\":[]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n";
static const char RUNNING_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"active\":true,\"stop"
    "ping\":false,\"asking\":false,\"status\":\"running, issue #576, 0 s, 0 tokens\",\"why\":\"Publish, Discard and R"
    "etry come when the run has ended.\",\"answer\":\"Start was refused: another run is going.\",\"listing\":\"The op"
    "en issues come back here when the run has ended.\",\"issues\":[],\"result\":\"\",\"pull\":\"\",\"report\":\"\","
    "\"files\":[]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n";
static const char READY_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"status\":\"ready, issue #576, 0 s, 0 tokens\",\"why\":\"\",\"answer\":\"\",\"li"
    "sting\":\"Open issues listed: 2.\",\"issues\":[{\"n\":\"576\",\"t\":\"README: name the licence\"},{\"n\":\"577\""
    ",\"t\":\"Say \\\"hello\\\"\"}],\"result\":\"3 files, +120 -4, good\",\"pull\":\"\",\"report\":\"The agent wrote "
    "a report.\",\"files\":[{\"t\":\"M +100 -2 README.md\"},{\"t\":\"A +20 -2 docs/b.md\"},{\"t\":\"(1 more)\"}]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":true}}\n";
static const char REFUSED_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"status\":\"ready, issue #576, 0 s, 0 tokens\",\"why\":\"Publish is off: the pat"
    "ch has a symbolic link.\",\"answer\":\"\",\"listing\":\"Open issues listed: 2.\",\"issues\":[{\"n\":\"576\",\"t"
    "\":\"README: name the licence\"},{\"n\":\"577\",\"t\":\"Say \\\"hello\\\"\"}],\"result\":\"3 files, +120 -4, the"
    " patch has a symbolic link\",\"pull\":\"\",\"report\":\"The agent wrote a report.\",\"files\":[{\"t\":\"M +100 -"
    "2 README.md\"},{\"t\":\"A +20 -2 docs/b.md\"},{\"t\":\"(1 more)\"}]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":true}}\n";
static const char PUBLISHED_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"status\":\"published, issue #576, 0 s, 0 tokens\",\"why\":\"Publish is done: th"
    "is run has its pull request.\",\"answer\":\"\",\"listing\":\"Open issues listed: 2.\",\"issues\":[{\"n\":\"576\""
    ",\"t\":\"README: name the licence\"},{\"n\":\"577\",\"t\":\"Say \\\"hello\\\"\"}],\"result\":\"3 files, +120 -4,"
    " good\",\"pull\":\"Pull request #812 open, 28 of 31 checks passed\",\"report\":\"The agent wrote a report.\",\"files\":[{\"t\":\"M +"
    "100 -2 README.md\"},{\"t\":\"A +20 -2 docs/b.md\"},{\"t\":\"(1 more)\"}]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":true}}\n";
static const char STOPPING_DIFF[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/stopping\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/status\",\"value\":\"stopping, issue"
    " #576, 0 s, 0 tokens\"}}\n";

static look_arena arenas[2];
static a2ui_view_surface_t before;
static a2ui_view_surface_t after;
static a2ui_view_scratch_t scratch;
static char out_room[OUT_BYTES];
static core_buf_t out;

static void init_surface(a2ui_view_surface_t *surface, look_arena *arena) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    (void)a2ui_view_init(surface, &caps, &mem);
}

static a2ui_view_rc_t draw(a2ui_view_surface_t *surface, const run_screen_sight *sight, uint32_t bytes, uint32_t index) {
    uiscreens_draw request = {.state = sight, .bytes = bytes, .surface = index, .out = surface, .scratch = &scratch};
    a2ui_view_reset(surface);
    return run_screen_render(&request);
}

static bool emits(const run_screen_sight *sight) {
    init_surface(&before, &arenas[0]);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    if (draw(&before, sight, sight == NULL ? 0u : sizeof *sight, 0u) != A2UI_VIEW_OK) return false;
    return a2ui_view_emit_full(&before, &scratch, &out) == A2UI_VIEW_OK;
}

static void shows(ctest_t *test, const run_screen_sight *sight, const char *data) {
    size_t parts = strlen(look_golden_parts);
    CHECK(test, emits(sight));
    CHECK(test, core_buf_len(&out) > parts);
    if (core_buf_len(&out) <= parts) return;
    CHECK_EQ_MEM(test, out_room, parts, look_golden_parts, parts);
    CHECK_EQ_MEM(test, out_room + parts, core_buf_len(&out) - parts, data, strlen(data));
}

static run_ledger_row *open_run(uint8_t phase) {
    run_ledger_row *row = look_kit_open(phase);
    look_kit_list("576\tREADME: name the licence\n577\tSay \"hello\"\n", 2u);
    return row;
}

static run_ledger_row *open_result(uint8_t phase) {
    run_ledger_row *row = open_run(phase);
    row->files = FILES;
    row->added = ADDED;
    row->removed = REMOVED;
    row->has_report = 1;
    look_kit_rows("M 100 2 README.md\nA 20 2 docs/b.md\n");
    return row;
}

static void t_no_run_is_pinned(ctest_t *test) {
    run_screen_sight none = {.screen = NULL};
    (void)look_kit_open(RUN_PHASE_FREE);
    shows(test, &look_kit_sight, IDLE_DATA);
    CHECK_EQ_U64(test, before.comp_count, RUN_SCREEN_COMPS);
    CHECK_EQ_U64(test, before.prop_count, RUN_SCREEN_PROPS);
    CHECK_EQ_U64(test, before.data_count, RUN_SCREEN_DATA);
    CHECK(test, emits(&none));
    CHECK(test, emits(NULL));
}

static void t_a_live_run_is_pinned(ctest_t *test) {
    run_ledger_row *row = open_run(RUN_PHASE_PREPARING);
    shows(test, &look_kit_sight, PREPARING_DATA);
    row->phase = RUN_PHASE_RUNNING;
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    shows(test, &look_kit_sight, RUNNING_DATA);
}

static void t_an_ended_run_is_pinned(ctest_t *test) {
    run_ledger_row *row = open_result(RUN_PHASE_READY);
    shows(test, &look_kit_sight, READY_DATA);
    row->verdict = RUN_PATCH_LINK;
    shows(test, &look_kit_sight, REFUSED_DATA);
    row = open_result(RUN_PHASE_PUBLISHED);
    row->pull = PULL;
    row->pull_state = RUN_PULL_OPEN;
    row->total = TOTAL;
    row->passed = PASSED;
    shows(test, &look_kit_sight, PUBLISHED_DATA);
}

static void t_a_stop_changes_three_paths(ctest_t *test) {
    (void)open_run(RUN_PHASE_RUNNING);
    look_kit_ledger.rows[0].stage = RUN_STAGE_NONE;
    CHECK(test, emits(&look_kit_sight));
    init_surface(&after, &arenas[1]);
    look_kit_view.stopping = 1;
    CHECK_EQ_I64(test, draw(&after, &look_kit_sight, sizeof look_kit_sight, 0u), A2UI_VIEW_OK);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&before, &after, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, out_room, core_buf_len(&out), STOPPING_DIFF, sizeof STOPPING_DIFF - 1u);
}

static void t_rows_of_another_run_are_not_shown(ctest_t *test) {
    (void)open_result(RUN_PHASE_READY);
    look_kit_view.run_id++;
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, strstr(core_buf_cstr(&out), "\"files\":[{\"t\":\"(3 more)\"}]") != NULL);
}

static void t_other_draws_are_refused(ctest_t *test) {
    init_surface(&before, &arenas[0]);
    CHECK_EQ_I64(test, draw(&before, &look_kit_sight, sizeof look_kit_sight, 1u), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, before.surface_id.len, 0u);
    CHECK_EQ_I64(test, draw(&before, &look_kit_sight, SHORT_STATE, 0u), A2UI_VIEW_BAD_ARG);
    CHECK_EQ_I64(test, run_screen_render(NULL), A2UI_VIEW_BAD_ARG);
}

static void fill_issues(char letter) {
    static char text[RUN_ISSUES_TEXT_MAX + 1];
    core_buf_t list;
    (void)core_buf_init(&list, text, sizeof text);
    for (uint32_t index = 0; index < LISTING_ROWS_MAX; index++) {
        core_buf_put_u64(&list, FIRST_ISSUE + index);
        core_buf_put_char(&list, '\t');
        for (uint32_t place = 0; place < LISTING_TITLE_MAX; place++) core_buf_put_char(&list, letter);
        core_buf_put_char(&list, '\n');
    }
    look_kit_list(text, LISTING_ROWS_MAX);
}

static void fill_files(void) {
    static char text[RUN_PATCH_ROWS_MAX];
    core_buf_t rows;
    (void)core_buf_init(&rows, text, sizeof text);
    for (uint32_t index = 0; index < ROWS_FULL; index++) {
        core_buf_put_str(&rows, core_str_from_cstr("M+x 1 2 "));
        for (uint32_t place = 0; place < PATH_FILL; place++) core_buf_put_char(&rows, '"');
        core_buf_put_char(&rows, '\n');
    }
    look_kit_rows(text);
}

static size_t count_of(const char *word) {
    size_t count = 0;
    for (const char *place = strstr(core_buf_cstr(&out), word); place != NULL; place = strstr(place + 1, word)) count++;
    return count;
}

static void t_the_lists_keep_to_their_share(ctest_t *test) {
    (void)open_result(RUN_PHASE_READY);
    fill_issues('W');
    fill_files();
    look_kit_ledger.rows[0].files = FILES_MOST;
    CHECK(test, emits(&look_kit_sight));
    CHECK_EQ_U64(test, count_of("{\"n\":"), RUN_SCREEN_ISSUES_MAX);
    CHECK_EQ_U64(test, count_of("\"t\":\"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW...\"}"), RUN_SCREEN_ISSUES_MAX);
    CHECK_EQ_U64(test, count_of("{\"t\":\"M+x +1 -2 ..."), ROWS_FULL);
    CHECK(test, core_buf_len(&out) - strlen(look_golden_parts) < SHARE_MOST);
}

static void t_a_full_screen_fits(ctest_t *test) {
    run_ledger_row *row = open_result(RUN_PHASE_READY);
    row->files = FILES_MOST;
    row->tokens[0] = UINT64_MAX;
    fill_issues('"');
    fill_files();
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, core_buf_len(&out) - strlen(look_golden_parts) < DATA_MOST);
    CHECK(test, strstr(core_buf_cstr(&out), "\"n\":\"99999919\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "more)\"}]") != NULL);
}

CTEST_SUITE("run_look",
            {"no_run_is_pinned", t_no_run_is_pinned},
            {"a_live_run_is_pinned", t_a_live_run_is_pinned},
            {"an_ended_run_is_pinned", t_an_ended_run_is_pinned},
            {"a_stop_changes_three_paths", t_a_stop_changes_three_paths},
            {"rows_of_another_run_are_not_shown", t_rows_of_another_run_are_not_shown},
            {"other_draws_are_refused", t_other_draws_are_refused},
            {"the_lists_keep_to_their_share", t_the_lists_keep_to_their_share},
            {"a_full_screen_fits", t_a_full_screen_fits})
