#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_screen/tests/look_golden.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OUT_BYTES = 65536, SHORT_STATE = 7, DATA_MOST = 32768, SHARE_MOST = 3988, PATH_FILL = 240, ROWS_FULL = 8, FIRST_ISSUE = 99999900 };

enum { OLDER_RUN = 990 };

enum { FILES = 3, ADDED = 120, REMOVED = 4, PULL = 812, TOTAL = 31, PASSED = 28, FILES_MOST = 64 };

typedef struct look_arena {
    a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
    a2ui_view_prop_t props[RUN_SCREEN_PROPS];
    a2ui_view_data_t data[RUN_SCREEN_DATA];
    char text[RUN_SCREEN_TEXT];
} look_arena;

static const char IDLE_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"run\":\"\",\"phase\":\"\",\"time\":\"\",\"facts\":\"\",\"why\":\"\",\"answer\":"
    "\"\",\"listing\":\"No run yet: choose an issue and press Start. Open issues listed: 0.\",\"issues\":[],\"result"
    "\":\"\",\"pull\":\"\",\"files\":[],\"earlier\":[],\"patch\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":false}}\n";
static const char PREPARING_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\",\"active\":true,\"stop"
    "ping\":false,\"asking\":false,\"run\":\"1000\",\"phase\":\"Preparing\",\"time\":\"0 s\",\"facts\":\"Issue #576 README"
    ": name the licence, 0 tokens\",\"why\":\"\",\"answer\":\"\",\"listing\":\"One run is at "
    "work. The form and the open issues come back here when it has ended.\",\"issues\":[],\""
    "result\":\"\",\"pull\":\"\",\"files\":[],\"earlier\":[],\"patch\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":false}}\n";
static const char RUNNING_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\",\"active\":true,\"stop"
    "ping\":false,\"asking\":false,\"run\":\"1000\",\"phase\":\"Running\",\"time\":\"0 s\",\"facts\":\"Issue #576 README"
    ": name the licence, 0 tokens\",\"why\":\"\",\"answer\":\"Start was refused: ano"
    "ther run is going.\",\"listing\":\"One run is at work. "
    "The form and the open issues come back here when it has ended.\",\"issues\":[],\"resu"
    "lt\":\"\",\"pull\":\"\",\"files\":[],\"earlier\":[],\"patch\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":false}}\n";
static const char READY_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"run\":\"1000\",\"phase\":\"Ready\",\"time\":\"0 s\",\"facts\":\"Issue #576 README"
    ": name the licence, 0 tokens\",\"why\":\"\",\"answer\":\"\",\"listing\":\"Open issues listed: 2.\",\"issues\":[{\"n\":\"576\",\"t\":\"R"
    "EADME: name the licence\"},{\"n\":\"577\",\"t\":\"Say \\\"hello\\\"\"}],\"result\":\"3 files, +120 -4, patch che"
    "ck passed, with a report\",\"pull\":\"\",\"files\":[{\"t\":\"M +100 -2 README.md\"},{\"t\":\"A +20 -2 docs/b.md"
    "\"},{\"t\":\"(1 more)\"}],\"earlier\":[],\"patch\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":true}}\n";
static const char REFUSED_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"run\":\"1000\",\"phase\":\"The patch was refused\",\"time\":\"0 s\",\"facts\":"
    "\"Issue #576 README: name the licence, 0 tokens\",\"why\":\"Publish is off: the patch has a symbolic link. Retry starts the issue again, "
    "Discard removes the files of this run.\",\"answer\":\"\",\"listing\":\"Open issues listed: 2.\",\"issues\":[{\"n"
    "\":\"576\",\"t\":\"README: name the licence\"},{\"n\":\"577\",\"t\":\"Say \\\"hello\\\"\"}],\"result\":\"3 files"
    ", +120 -4, patch check failed, with a report\",\"pull\":\"\",\"files\":[{\"t\":\"M +100 -2 README.md\"},{\"t\":"
    "\"A +20 -2 docs/b.md\"},{\"t\":\"(1 more)\"}],\"earlier\":[],\"patch\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":true}}\n";
static const char PUBLISHED_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\",\"active\":false,\"sto"
    "pping\":false,\"asking\":false,\"run\":\"1000\",\"phase\":\"Published\",\"time\":\"0 s\",\"facts\":\"Issue #576 README"
    ": name the licence, 0 tokens\",\"why\":\"This run has its pull request. Discard removes its local files only; the pull request and "
    "its branch stay.\",\"answer\":\"\",\"listing\":\"Open issues listed: 2.\",\"issues\":[{\"n\":\"576\",\"t\":\"README: name the "
    "licence\"},{\"n\":\"577\",\"t\":\"Say \\\"hello\\\"\"}],\"result\":\"3 files, +120 -4, patch check passed, with "
    "a report\",\"pull\":\"Pull request #812 open, 28 of 31 checks passed: https://github.com/SimpleSoftwareOrg/jui/p"
    "ull/812\",\"files\":[{\"t\":\"M +100 -2 README.md\"},{\"t\":\"A +20 -2 docs/b.md\"},{\"t\":\"(1 more)\"}],\"earl"
    "ier\":[],\"patch\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":true}}\n";
static const char STOPPING_DIFF[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/stopping\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/phase\",\"value\":\"Stopping\"}}\n";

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

static const char *data_text(void) {
    const char *line = strchr(core_buf_cstr(&out), '\n');
    line = line == NULL ? NULL : strchr(line + 1, '\n');
    return line == NULL ? "" : line + 1;
}

static void shows(ctest_t *test, const run_screen_sight *sight, const char *data) {
    CHECK(test, emits(sight));
    CHECK_EQ_MEM(test, data_text(), strlen(data_text()), data, strlen(data));
}

static bool has(const char *text) {
    return strstr(core_buf_cstr(&out), text) != NULL;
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
    row->said.status = RUN_SAID_UNREAD;
    look_kit_rows("M 100 2 README.md\nA 20 2 docs/b.md\n");
    return row;
}

static void components_are_pinned(ctest_t *test) {
    static const char *const parts[] = {look_golden_first, look_golden_second, look_golden_third};
    const char *place = out_room;
    for (size_t part = 0; part < sizeof parts / sizeof parts[0]; part++) {
        size_t len = strlen(parts[part]);
        CHECK_EQ_MEM(test, place, len, parts[part], len);
        place += len;
    }
    CHECK(test, place == data_text());
}

static void t_no_run_is_pinned(ctest_t *test) {
    run_screen_sight none = {.screen = NULL};
    (void)look_kit_open(RUN_PHASE_FREE);
    shows(test, &look_kit_sight, IDLE_DATA);
    components_are_pinned(test);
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

static void t_the_page_follows_the_run(ctest_t *test) {
    (void)open_run(RUN_PHASE_RUNNING);
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("[\"run_title\",\"run_listing\",\"run_card\"]"));
    CHECK(test, has("[\"run_status\",\"run_buttons\",\"run_body\"]") && has("\"children\":[\"run_stop\"]") && has("\"child\":\"run_run\",\"weight\":4"));
    CHECK(test, has("\"children\":[\"run_log_area\"]}"));
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BUSY;
    CHECK(test, emits(&look_kit_sight) && has("\"run_status\",\"run_answer\",\"run_buttons\""));
}

static void t_a_published_run_fills_the_page(ctest_t *test) {
    open_result(RUN_PHASE_PUBLISHED)->pull = PULL;
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("\"run_listing\",\"run_lists\",\"run_card\"]"));
    CHECK(test, has("[\"run_status\",\"run_result\",\"run_pull\",\"run_why\",\"run_buttons\",\"run_body\"]"));
    CHECK(test, has("[\"run_log_area\",\"run_side\"]") && has("\"child\":\"run_run\",\"weight\":2"));
}

static bool offers(const char *buttons) {
    return emits(&look_kit_sight) && has(buttons);
}

static void t_only_buttons_that_work_are_shown(ctest_t *test) {
    run_ledger_row *row = open_run(RUN_PHASE_PREPARING);
    CHECK(test, offers("\"children\":[\"run_stop\"]"));
    look_kit_view.stopping = 1;
    CHECK(test, offers("\"children\":[\"run_stop\"]"));
    row->phase = RUN_PHASE_HARVESTING;
    CHECK(test, offers("[\"run_status\",\"run_why\",\"run_body\"]"));
    row->phase = RUN_PHASE_FAILED;
    CHECK(test, offers("\"children\":[\"run_retry\",\"run_discard\"]") && has("\"why\":\"Publish is off, the run failed: "));
    row = open_result(RUN_PHASE_READY);
    row->patch_bytes = LOOK_KIT_BYTES;
    row->patch[0] = 1;
    CHECK(test, offers("[\"run_publish\",\"run_show\",\"run_said\",\"run_retry\",\"run_discard\"]"));
    row->refused = RUN_WHY_SECRET;
    CHECK(test, offers("[\"run_show\",\"run_said\",\"run_retry\",\"run_discard\"]") && has("\"why\":\"Publish is off, publishing failed: "));
    row->phase = RUN_PHASE_DISCARDED;
    CHECK(test, offers("[\"run_show\",\"run_said\",\"run_retry\"]"));
}

static bool form_is(uint32_t limit, uint32_t working, bool there, const char *line) {
    run_ledger_row *row = open_run(RUN_PHASE_READY);
    look_kit_ledger.used = 2;
    row[1] = row[0];
    row[0].run_id = OLDER_RUN;
    look_kit_ledger.limit = limit;
    for (uint32_t index = 0; index < working; index++) row[index].phase = RUN_PHASE_RUNNING;
    if (!emits(&look_kit_sight) || !has(line)) return false;
    if (has("[\"run_title\",\"run_form\",") != there || has("\"n\":\"576\"") != there) return false;
    return has("\"active\":false") == there;
}

static void t_the_form_is_there_while_a_run_may_start(ctest_t *test) {
    static const char one[] = "\"listing\":\"One run is at work. ";
    static const char two[] = "\"listing\":\"Two runs are at work. ";
    static const char list[] = "\"listing\":\"Open issues listed: 2.\"";
    CHECK(test, form_is(1, 0, true, list) && form_is(1, 1, false, one) && form_is(1, 0, true, list));
    CHECK(test, form_is(2, 0, true, list) && form_is(2, 1, true, list) && form_is(2, 2, false, two));
    CHECK(test, form_is(2, 1, true, list));
    CHECK(test, form_is(1, 2, false, two));
}

static void t_a_refused_start_shows_without_a_run(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_view.verb = RUN_VERB_START;
    look_kit_view.answer = RUN_ANSWER_BAD_LIMIT;
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("Start was refused: minutes go from 1 to 60 and steps from 1 to 500."));
    look_kit_view.answer = RUN_ANSWER_BAD_ISSUE;
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("[\"run_title\",\"run_form\",\"run_answer\",\"run_listing\",\"run_lists\"]"));
}

static bool toned(const char *tone, const char *start) {
    const char *phase = emits(&look_kit_sight) ? strstr(core_buf_cstr(&out), "\"child\":\"run_facts\",\"variant\":\"") : NULL;
    const char *button = strstr(core_buf_cstr(&out), "\"message\":\"Another run is going\"}],\"variant\":\"");
    if (phase == NULL || button == NULL) return false;
    phase += strlen("\"child\":\"run_facts\",\"variant\":\"");
    button += strlen("\"message\":\"Another run is going\"}],\"variant\":\"");
    return strncmp(phase, tone, strlen(tone)) == 0 && strncmp(button, start, strlen(start)) == 0;
}

static void t_the_colour_says_how_the_run_stands(ctest_t *test) {
    run_ledger_row *row = open_run(RUN_PHASE_RUNNING);
    CHECK(test, toned("default\"", "primary\""));
    row->phase = RUN_PHASE_FAILED;
    CHECK(test, toned("error\"", "primary\""));
    row = open_result(RUN_PHASE_READY);
    CHECK(test, toned("success\"", "default\""));
    row->stage = RUN_STAGE_PUBLISH;
    CHECK(test, toned("warning\"", "default\""));
    row->refused = RUN_WHY_SECRET;
    CHECK(test, toned("error\"", "primary\""));
    row->verdict = RUN_PATCH_LINK;
    CHECK(test, toned("error\"", "primary\""));
    row = open_result(RUN_PHASE_PUBLISHED);
    CHECK(test, toned("success\"", "primary\""));
}

static bool publish_is(const char *want) {
    static const char before_it[] = "\"message\":\"Only a ready run with a good patch can be published\"}],\"variant\":\"";
    const char *place = emits(&look_kit_sight) ? strstr(core_buf_cstr(&out), before_it) : NULL;
    return place != NULL && strncmp(place + sizeof before_it - 1u, want, strlen(want)) == 0;
}

static void t_a_crashed_agent_gets_no_check_mark(ctest_t *test) {
    run_ledger_row *row = open_result(RUN_PHASE_READY);
    CHECK(test, toned("success\"", "default\"") && publish_is("primary\""));
    row->outcome = RUN_AGENT_CRASHED;
    CHECK(test, toned("warning\"", "default\"") && publish_is("default\""));
    CHECK(test, has("\"path\":\"/can/publish\",\"value\":true"));
    row->outcome = RUN_AGENT_TIMEOUT;
    CHECK(test, toned("warning\"", "default\"") && publish_is("default\""));
}

static size_t count_of(const char *word) {
    size_t count = 0;
    for (const char *place = strstr(core_buf_cstr(&out), word); place != NULL; place = strstr(place + 1, word)) count++;
    return count;
}

static run_ledger_row *open_two(uint8_t older, uint8_t newer) {
    run_ledger_row *row = open_run(newer);
    row[1] = row[0];
    row[0].run_id = OLDER_RUN;
    row[0].phase = older;
    look_kit_ledger.used = 2;
    return row;
}

static void t_earlier_runs_have_only_the_buttons_that_make_sense(ctest_t *test) {
    run_ledger_row *row = open_two(RUN_PHASE_READY, RUN_PHASE_PUBLISHED);
    CHECK(test, emits(&look_kit_sight) && has("[\"run_issues\",\"run_earlier\"]"));
    CHECK(test, has("\"earlier\":[{\"t\":\"#576 README: name the licence, Ready\",\"publish\":[{\"run\":\"990\"}],\"discard\":[{\"run\":\"990\"}],"
                    "\"retry\":[{\"run\":\"990\"}]}]"));
    row->verdict = RUN_PATCH_EMPTY;
    CHECK(test, emits(&look_kit_sight) && has("\"publish\":[],\"discard\":[{\"run\":\"990\"}],\"retry\":[{\"run\":\"990\"}]"));
    row->phase = RUN_PHASE_PUBLISHED;
    CHECK(test, emits(&look_kit_sight) && has("\"publish\":[],\"discard\":[{\"run\":\"990\"}],\"retry\":[{\"run\":\"990\"}]"));
    row->phase = RUN_PHASE_DISCARDED;
    CHECK(test, emits(&look_kit_sight) && has("\"publish\":[],\"discard\":[],\"retry\":[{\"run\":\"990\"}]"));
}

static void t_no_retry_is_offered_while_a_run_is_live(ctest_t *test) {
    (void)open_two(RUN_PHASE_READY, RUN_PHASE_RUNNING);
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("\"run_listing\",\"run_lists\",\"run_card\"]") && has("\"children\":[\"run_earlier\"]"));
    CHECK(test, has("\"publish\":[{\"run\":\"990\"}],\"discard\":[{\"run\":\"990\"}],\"retry\":[]}]"));
}

static void t_five_earlier_runs_newest_first(ctest_t *test) {
    static run_ledger_row one;
    one = *open_run(RUN_PHASE_PUBLISHED);
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].issue = index + 1u;
    }
    CHECK(test, emits(&look_kit_sight));
    CHECK_EQ_U64(test, count_of("{\"t\":\"#"), RUN_SCREEN_EARLIER_MAX);
    CHECK(test, has("\"earlier\":[{\"t\":\"#63, Published\"") && has("{\"t\":\"#59, Published\""));
}

static void open_runs(uint8_t phase, uint32_t used) {
    static run_ledger_row one;
    one = *open_run(phase);
    look_kit_ledger.used = used;
    for (uint32_t index = 0; index < used; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].issue = index + 1u;
    }
}

static void t_runs_to_publish_come_first(ctest_t *test) {
    open_runs(RUN_PHASE_DISCARDED, 10u);
    look_kit_ledger.rows[0].phase = RUN_PHASE_READY;
    look_kit_ledger.rows[2].phase = RUN_PHASE_READY;
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("\"earlier\":[{\"t\":\"#3, Ready") && has("\"retry\":[{\"run\":\"1000\"}]},{\"t\":\"#1, Ready"));
    CHECK(test, has("{\"t\":\"#9, Discarded") && has("{\"t\":\"#7, Discarded") && !has("{\"t\":\"#6, "));
    CHECK(test, !has("can be published. Publish or discard"));
}

static void t_runs_to_publish_that_find_no_place_are_counted(ctest_t *test) {
    open_runs(RUN_PHASE_READY, RUN_LEDGER_ROWS);
    CHECK(test, emits(&look_kit_sight));
    CHECK_EQ_U64(test, count_of("{\"t\":\"#"), RUN_SCREEN_EARLIER_MAX);
    CHECK(test, has("{\"t\":\"58 more can be published. Publish or discard one of these to see the next.\"}]"));
    look_kit_ledger.used = RUN_SCREEN_EARLIER_MAX + 1u;
    CHECK(test, emits(&look_kit_sight) && !has("more can be published"));
}

static bool same_props(const a2ui_view_comp_t *left, const a2ui_view_comp_t *right) {
    if (!core_str_eq(left->comp_id, right->comp_id) || left->prop_count != right->prop_count) return false;
    for (size_t index = 0; index < left->prop_count; index++) {
        const a2ui_view_prop_t *old = &before.mem.props[left->prop_start + index];
        const a2ui_view_prop_t *now = &after.mem.props[right->prop_start + index];
        if (!core_str_eq(old->key, now->key) || !core_str_eq(old->json, now->json)) return false;
    }
    return true;
}

static void t_six_components_follow_the_run(ctest_t *test) {
    static const char *const moving[] = {"run_page", "run_start", "run_run", "run_phase", "run_buttons", "run_body"};
    size_t moved = 0;
    (void)look_kit_open(RUN_PHASE_FREE);
    CHECK(test, emits(&look_kit_sight));
    (void)open_result(RUN_PHASE_READY);
    init_surface(&after, &arenas[1]);
    CHECK_EQ_I64(test, draw(&after, &look_kit_sight, sizeof look_kit_sight, 0u), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, before.comp_count, after.comp_count);
    for (size_t index = 0; index < before.comp_count; index++) {
        if (same_props(&before.mem.comps[index], &after.mem.comps[index])) continue;
        CHECK(test, moved < 6u && core_str_eq(before.mem.comps[index].comp_id, core_str_from_cstr(moving[moved])));
        moved++;
    }
    CHECK_EQ_U64(test, moved, 6u);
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
    CHECK(test, has("\"files\":[{\"t\":\"(3 more)\"}]"));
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

static void t_the_lists_keep_to_their_share(ctest_t *test) {
    (void)open_result(RUN_PHASE_READY);
    fill_issues('W');
    fill_files();
    look_kit_ledger.rows[0].files = FILES_MOST;
    CHECK(test, emits(&look_kit_sight));
    CHECK_EQ_U64(test, count_of("{\"n\":"), RUN_SCREEN_ISSUES_MAX);
    CHECK_EQ_U64(test, count_of("\"t\":\"WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW...\"}"), RUN_SCREEN_ISSUES_MAX);
    CHECK_EQ_U64(test, count_of("{\"t\":\"M+x +1 -2 ..."), ROWS_FULL);
    CHECK(test, strlen(data_text()) < SHARE_MOST);
}

static void t_the_start_of_a_list_row_names_its_issue(ctest_t *test) {
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_list("576\tREADME: name the licence\n577\tSay \"hello\"\n", 2u);
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, has("{\"id\":\"issue_start\",\"component\":\"Button\",\"child\":\"issue_start_label\",\"accessibility\":{\"label\":"
                    "{\"@call\":\"formatString\",\"args\":{\"value\":\"Start ${n}\"}}},"));
    CHECK(test, has("{\"n\":\"576\",") && has("{\"n\":\"577\","));
}

static void t_a_full_screen_fits(ctest_t *test) {
    run_ledger_row *row = open_result(RUN_PHASE_READY);
    row->files = FILES_MOST;
    row->tokens[0] = UINT64_MAX;
    fill_issues('"');
    fill_files();
    CHECK(test, emits(&look_kit_sight));
    CHECK(test, strlen(data_text()) < DATA_MOST);
    CHECK(test, has("\"n\":\"99999919\""));
    CHECK(test, has("more)\"}]"));
}

CTEST_SUITE("run_look",
            {"no_run_is_pinned", t_no_run_is_pinned},
            {"a_live_run_is_pinned", t_a_live_run_is_pinned},
            {"an_ended_run_is_pinned", t_an_ended_run_is_pinned},
            {"the_page_follows_the_run", t_the_page_follows_the_run},
            {"a_published_run_fills_the_page", t_a_published_run_fills_the_page},
            {"only_buttons_that_work_are_shown", t_only_buttons_that_work_are_shown},
            {"the_form_is_there_while_a_run_may_start", t_the_form_is_there_while_a_run_may_start},
            {"a_refused_start_shows_without_a_run", t_a_refused_start_shows_without_a_run},
            {"the_colour_says_how_the_run_stands", t_the_colour_says_how_the_run_stands},
            {"earlier_runs_have_only_the_buttons_that_make_sense", t_earlier_runs_have_only_the_buttons_that_make_sense},
            {"no_retry_is_offered_while_a_run_is_live", t_no_retry_is_offered_while_a_run_is_live},
            {"five_earlier_runs_newest_first", t_five_earlier_runs_newest_first},
            {"runs_to_publish_come_first", t_runs_to_publish_come_first},
            {"runs_to_publish_that_find_no_place_are_counted", t_runs_to_publish_that_find_no_place_are_counted},
            {"a_crashed_agent_gets_no_check_mark", t_a_crashed_agent_gets_no_check_mark},
            {"six_components_follow_the_run", t_six_components_follow_the_run},
            {"a_stop_changes_three_paths", t_a_stop_changes_three_paths},
            {"rows_of_another_run_are_not_shown", t_rows_of_another_run_are_not_shown},
            {"other_draws_are_refused", t_other_draws_are_refused},
            {"the_start_of_a_list_row_names_its_issue", t_the_start_of_a_list_row_names_its_issue},
            {"the_lists_keep_to_their_share", t_the_lists_keep_to_their_share},
            {"a_full_screen_fits", t_a_full_screen_fits})
