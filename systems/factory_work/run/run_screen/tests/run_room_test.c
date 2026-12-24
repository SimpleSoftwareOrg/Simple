#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum {
    FRAME_TEXT_BYTES = 8192, LOG_SHARE = 2048, LABEL_COPIES = 3, NUMBER_MOST = 20, ISSUE_DIGITS = 8, FILES_MOST = 64, PATH_FILL = 240,
    ROWS_FULL = 8, LABEL_REPAIR = 6
};

enum { SAID_MESSAGES = 4, SAID_STATES_MOST = RUN_SAID_WHOLE * SAID_MESSAGES + SAID_MESSAGES - 1, FULLEST_SAID = 22 };

enum { JUI_LOG_TEXT_MOST = 6144, PARTS_MOST = 1000 };

enum { JUI_LOG_LINES_KEPT = 256, JUI_LOG_BYTES_KEPT = 8192 };

_Static_assert(RUN_SHOW_ROWS_MAX <= JUI_LOG_LINES_KEPT && RUN_SHOW_TEXT_MAX <= JUI_LOG_BYTES_KEPT, "the log never drops a line of a part");

static const char log_own_words[] = "Jump to end";

enum { PULL_MOST = 99999999, FIRST_ISSUE = 99999900, TOTAL = 60000, PASSED = 50000, FAILED = 10000, QUARTER_S = 900 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char text[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static a2ui_view_scratch_t scratch;

static bool draw(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, text};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    (void)a2ui_view_init(&surface, &caps, &mem);
    return run_screen_render(&request) == A2UI_VIEW_OK;
}

static bool is_key(core_str_t key, const char *want) {
    return core_str_eq(key, core_str_from_cstr(want));
}

static bool on_the_page(const char *child) {
    for (size_t index = 0; index < surface.comp_count; index++) {
        const a2ui_view_comp_t *comp = &surface.mem.comps[index];
        if (!is_key(comp->comp_id, "run_page")) continue;
        for (size_t each = 0; each < comp->prop_count; each++) {
            if (core_str_find(surface.mem.props[comp->prop_start + each].json, core_str_from_cstr(child)) != CORE_NPOS) return true;
        }
    }
    return false;
}

static bool is_drawn(core_str_t name) {
    static const char *const both[] = {"run_answer", "run_log", "/answer"};
    bool paged = look_kit_view.patch.open != 0u;
    if (is_key(name, "run_title")) return on_the_page("\"run_head\"");
    if (core_str_starts_with(name, core_str_from_cstr("disk_")) || is_key(name, "/disk")) return false;
    if (core_str_starts_with(name, core_str_from_cstr("patch_")) || is_key(name, "/patch")) return paged;
    for (size_t index = 0; paged && index < sizeof both / sizeof both[0]; index++) {
        if (is_key(name, both[index])) return true;
    }
    return !paged;
}

static size_t quoted(core_str_t json) {
    size_t total = 0;
    bool inside = false;
    for (size_t place = 0; place < json.len; place++) {
        if (inside && json.ptr[place] == '\\') place++;
        else if (json.ptr[place] == '"') inside = !inside;
        if (inside) total++;
    }
    return total;
}

static size_t to_the_end(core_str_t rest) {
    size_t total = 0;
    for (size_t place = 0; place < rest.len && rest.ptr[place] != '"'; place++) {
        if (rest.ptr[place] == '\\') place++;
        total++;
    }
    return total;
}

static bool is_list(core_str_t path) {
    static const char *const lists[] = {"/issues", "/earlier", "/other", "/card", "/files"};
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        if (is_key(path, lists[index])) return true;
    }
    return false;
}

static size_t drawn_of_rows(core_str_t rows) {
    core_str_t mark = core_str_from_cstr("\"t\":\"");
    size_t total = 0;
    for (size_t place = core_str_find(rows, mark); place != CORE_NPOS; place = core_str_find(rows, mark)) {
        rows = (core_str_t){rows.ptr + place + mark.len, rows.len - place - mark.len};
        total += to_the_end(rows);
    }
    return total;
}

static size_t rows_with(const char *list) {
    core_str_t mark = core_str_from_cstr(list);
    size_t total = 0;
    for (size_t index = 0; index < surface.data_count; index++) {
        core_str_t rest = surface.mem.data[index].json;
        if (!is_key(surface.mem.data[index].path, "/earlier")) continue;
        for (size_t place = core_str_find(rest, mark); place != CORE_NPOS; place = core_str_find(rest, mark)) {
            rest = (core_str_t){rest.ptr + place + mark.len, rest.len - place - mark.len};
            total++;
        }
    }
    return total;
}

static size_t repeats(core_str_t name) {
    static const char *const lists[][2] = {{"earlier_publish", "\"publish\":[{"}, {"earlier_drop", "\"drop\":[{"},
                                           {"earlier_discard", "\"discard\":[{"}, {"earlier_retry", "\"retry\":[{"}};
    if (is_key(name, "earlier_title")) return 1u;
    if (is_key(name, "issue_end")) return run_screen_issues_shown(&look_kit_sight) + run_screen_earlier(&look_kit_sight);
    if (core_str_starts_with(name, core_str_from_cstr("issue_"))) return run_screen_issues_shown(&look_kit_sight);
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        if (core_str_starts_with(name, core_str_from_cstr(lists[index][0]))) return rows_with(lists[index][1]);
    }
    return core_str_starts_with(name, core_str_from_cstr("earlier_")) ? run_screen_earlier(&look_kit_sight) : 1u;
}

static size_t called(core_str_t json, size_t digits) {
    static const char start[] = "\"args\":{\"value\":\"";
    size_t place = core_str_find(json, core_str_from_cstr(start));
    size_t total = 0;
    if (core_str_starts_with(json, core_str_from_cstr("{\"@path\""))) return 0;
    if (place == CORE_NPOS) return quoted(json);
    for (place += sizeof start - 1u; place < json.len && json.ptr[place] != '"'; place++) {
        if (json.ptr[place] != '$') {
            total++;
            continue;
        }
        total += digits;
        while (place < json.len && json.ptr[place] != '}') place++;
    }
    return total;
}

static size_t copies(core_str_t name) {
    core_str_t label = core_str_from_cstr("_label");
    core_str_t end = {.ptr = name.ptr + name.len - label.len, .len = label.len};
    return name.len > label.len && core_str_eq(end, label) ? LABEL_COPIES : 1u;
}

static size_t digits_of(core_str_t name) {
    return core_str_starts_with(name, core_str_from_cstr("issue_")) ? ISSUE_DIGITS : NUMBER_MOST;
}

static bool is_said(core_str_t key) {
    static const char *const keys[] = {"text", "title", "label", "value", "accessibility"};
    for (size_t index = 0; index < sizeof keys / sizeof keys[0]; index++) {
        if (is_key(key, keys[index])) return true;
    }
    return false;
}

static size_t words_of_components(void) {
    size_t total = 0;
    for (size_t index = 0; index < surface.comp_count; index++) {
        const a2ui_view_comp_t *comp = &surface.mem.comps[index];
        if (!is_drawn(comp->comp_id)) continue;
        for (size_t each = 0; each < comp->prop_count; each++) {
            const a2ui_view_prop_t *prop = &surface.mem.props[comp->prop_start + each];
            if (is_said(prop->key)) total += called(prop->json, digits_of(comp->comp_id)) * repeats(comp->comp_id) * copies(comp->comp_id);
        }
    }
    return total;
}

static size_t words_of_data(void) {
    size_t total = 0;
    for (size_t index = 0; index < surface.data_count; index++) {
        const a2ui_view_data_t *one = &surface.mem.data[index];
        if (is_drawn(one->path)) total += is_list(one->path) ? drawn_of_rows(one->json) : quoted(one->json);
    }
    return total;
}

static void fill_issues(void) {
    static char list[RUN_ISSUES_TEXT_MAX + 1];
    core_buf_t rows;
    (void)core_buf_init(&rows, list, sizeof list);
    for (uint32_t index = 0; index < LISTING_ROWS_MAX; index++) {
        core_buf_put_u64(&rows, FIRST_ISSUE + index);
        core_buf_put_char(&rows, '\t');
        for (uint32_t place = 0; place < LISTING_TITLE_MAX / 4u; place++) core_buf_put_str(&rows, core_str_from_cstr("\xf0\x9d\x90\x96"));
        core_buf_put_char(&rows, '\n');
    }
    look_kit_list(list, LISTING_ROWS_MAX);
}

static void fill_files(void) {
    static char list[RUN_PATCH_ROWS_MAX];
    core_buf_t rows;
    (void)core_buf_init(&rows, list, sizeof list);
    for (uint32_t index = 0; index < ROWS_FULL; index++) {
        core_buf_put_str(&rows, core_str_from_cstr("M+x 4000000000 4000000000 "));
        for (uint32_t place = 0; place < PATH_FILL; place++) core_buf_put_char(&rows, 'p');
        core_buf_put_char(&rows, '\n');
    }
    look_kit_rows(list);
}

static run_ledger_row *open_fullest(uint8_t phase, uint8_t stage, uint8_t reason) {
    run_ledger_row *row = look_kit_open(phase);
    fill_issues();
    fill_files();
    look_kit_place(0, UINT64_MAX, RUN_DISK_WARNING);
    look_kit_issues.reason = RUN_WHY_CONTENT;
    look_kit_issues.at_us = LOOK_KIT_SECOND;
    look_kit_view.now_us = LOOK_KIT_SECOND + (int64_t)QUARTER_S * LOOK_KIT_SECOND;
    look_kit_view.verb = RUN_VERB_PUBLISH;
    look_kit_view.answer = RUN_ANSWER_WRONG_STATE;
    row->stage = stage;
    row->reason = reason;
    row->issue = PULL_MOST;
    row->tokens[0] = UINT64_MAX;
    row->title_bytes = sizeof row->title;
    memset(row->title, 'W', sizeof row->title);
    row->outcome = RUN_AGENT_CRASHED;
    row->cause = RUN_AGENT_CAUSE_REFUSED;
    row->files = FILES_MOST;
    row->added = UINT32_MAX;
    row->removed = UINT32_MAX;
    row->met = UINT8_MAX;
    row->not_met = UINT8_MAX;
    row->not_checked = UINT8_MAX;
    return row;
}

static void add_pull(run_ledger_row *row) {
    row->pull = PULL_MOST;
    row->pull_state = RUN_PULL_OPEN;
    row->merge = RUN_MERGE_CONFLICT;
    row->total = TOTAL;
    row->passed = PASSED;
    row->failed = FAILED;
}

static void leaves_room_for_the_log(ctest_t *test) {
    CHECK(test, draw());
    CHECK(test, words_of_components() > 0u && words_of_data() > 0u);
    CHECK(test, words_of_components() + words_of_data() + LOG_SHARE <= FRAME_TEXT_BYTES);
}

static run_ledger_said said_at_most(uint32_t state) {
    return (run_ledger_said){.bytes = 1, .commands = UINT16_MAX, .failed = UINT16_MAX,
                             .status = (state / SAID_MESSAGES) & UINT8_MAX, .message = (state % SAID_MESSAGES) & UINT8_MAX};
}

static void title_of(run_ledger_row *row, const char *letter) {
    size_t size = strlen(letter);
    row->title_bytes = sizeof row->title / size * size & UINT16_MAX;
    for (size_t place = 0; place < row->title_bytes; place++) row->title[place] = letter[place % size];
}

static run_ledger_row *open_fullest_patch(void) {
    run_screen_patch *patch;
    run_ledger_row *row = open_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    row->run_id = INT64_MAX;
    row->issue = FIRST_ISSUE;
    row->outcome = RUN_AGENT_QUOTA;
    row->said = said_at_most(FULLEST_SAID);
    title_of(row, "W");
    patch = look_kit_patch(PARTS_MOST - 2u, PARTS_MOST);
    patch->bytes = UINT32_MAX;
    patch->marked = UINT32_MAX;
    memset(patch->lines, UINT8_MAX, sizeof patch->lines);
    return row;
}

static bool rows_have_room(void) {
    if (!draw() || words_of_data() == 0u) return false;
    return words_of_components() + words_of_data() + strlen(log_own_words) <= FRAME_TEXT_BYTES - JUI_LOG_TEXT_MOST;
}

static void t_a_patch_page_leaves_room_for_its_rows(ctest_t *test) {
    static const char *const letters[] = {"W", "\"", "\\", "\xC3\x84", "\xE2\x82\xAC", "\xF0\x9F\x8E\xB5"};
    run_ledger_row *row = open_fullest_patch();
    for (uint32_t state = 0; state <= SAID_STATES_MOST; state++) {
        row->said = said_at_most(state);
        CHECK(test, rows_have_room());
    }
    row->said = said_at_most(FULLEST_SAID);
    for (size_t index = 0; index < sizeof letters / sizeof letters[0]; index++) {
        title_of(row, letters[index]);
        CHECK(test, rows_have_room());
    }
}

static void t_every_end_of_a_run_leaves_that_room(ctest_t *test) {
    run_ledger_row *row = open_fullest_patch();
    for (uint8_t phase = RUN_PHASE_PREPARING; phase <= RUN_PHASE_DISCARDED; phase++) {
        for (uint8_t outcome = 0; outcome <= RUN_AGENT_CRASHED; outcome++) {
            for (uint8_t cause = 0; cause <= RUN_AGENT_CAUSE_SILENT; cause++) {
                row->phase = phase;
                row->outcome = outcome;
                row->cause = cause;
                CHECK(test, rows_have_room());
            }
        }
    }
}

static void t_every_refusal_leaves_that_room(ctest_t *test) {
    run_ledger_row *row = open_fullest_patch();
    for (uint8_t reason = 0; reason <= RUN_WHY_UNCHECKED; reason++) {
        row->refused = reason;
        CHECK(test, rows_have_room());
    }
}

static void t_every_failed_publish_leaves_that_room(ctest_t *test) {
    run_ledger_row *row = open_fullest_patch();
    for (uint8_t reason = 0; reason <= RUN_WHY_UNCHECKED; reason++) {
        row->reason = reason;
        CHECK(test, rows_have_room());
    }
}

static bool can_come(uint8_t verb, uint8_t answer) {
    bool starts = verb == RUN_VERB_START || verb == RUN_VERB_RETRY;
    return starts || (answer != RUN_ANSWER_BAD_ISSUE && answer != RUN_ANSWER_BAD_LIMIT);
}

static void t_every_answer_leaves_that_room(ctest_t *test) {
    static const uint32_t opened[] = {0, PARTS_MOST - 1u};
    (void)open_fullest_patch();
    for (uint8_t verb = RUN_VERB_START; verb < RUN_VERB_ISSUES; verb++) {
        for (uint8_t answer = 0; answer <= RUN_ANSWER_UNREAD; answer++) {
            for (size_t index = 0; index < sizeof opened / sizeof opened[0]; index++) {
                look_kit_view.verb = verb;
                look_kit_view.answer = answer;
                look_kit_view.patch.read.parts = opened[index];
                CHECK(test, !can_come(verb, answer) || rows_have_room());
            }
        }
    }
}

static void t_the_fullest_screen_leaves_room_for_the_log(ctest_t *test) {
    add_pull(open_fullest(RUN_PHASE_FAILED, RUN_STAGE_HARVEST, RUN_PATCH_WHY_UNCHECKED));
    leaves_room_for_the_log(test);
    add_pull(open_fullest(RUN_PHASE_FAILED, RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET));
    leaves_room_for_the_log(test);
    add_pull(open_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT));
    leaves_room_for_the_log(test);
    add_pull(open_fullest(RUN_PHASE_PUBLISHED, RUN_STAGE_NONE, 0));
    leaves_room_for_the_log(test);
}

static void t_earlier_runs_leave_room_too(ctest_t *test) {
    static run_ledger_row one;
    one = *open_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = INT64_MAX - RUN_LEDGER_ROWS + index;
    }
    look_kit_view.run_id = look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].run_id;
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    add_pull(&look_kit_ledger.rows[RUN_LEDGER_ROWS - 1]);
    leaves_room_for_the_log(test);
}

static void t_earlier_runs_that_failed_leave_room_too(ctest_t *test) {
    static run_ledger_row one;
    one = *open_fullest(RUN_PHASE_FAILED, RUN_STAGE_BRIEF, RUN_BRIEF_WHY_SECRET);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = INT64_MAX - RUN_LEDGER_ROWS + index;
    }
    look_kit_view.run_id = look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].run_id;
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    leaves_room_for_the_log(test);
}

static void t_a_second_working_run_leaves_room_too(ctest_t *test) {
    static run_ledger_row one;
    one = *open_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = INT64_MAX - RUN_LEDGER_ROWS + index;
    }
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    look_kit_ledger.limit = RUN_RUNS_MAX;
    look_kit_ledger.rows[0].phase = RUN_PHASE_HARVESTING;
    look_kit_view.run_id = look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].run_id;
    add_pull(&look_kit_ledger.rows[RUN_LEDGER_ROWS - 1]);
    leaves_room_for_the_log(test);
    look_kit_ledger.rows[0].phase = RUN_PHASE_RUNNING;
    leaves_room_for_the_log(test);
    look_kit_ledger.rows[RUN_LEDGER_ROWS - 1].phase = RUN_PHASE_RUNNING;
    leaves_room_for_the_log(test);
}

static void open_beside(uint8_t card, uint8_t beside) {
    static run_ledger_row one;
    run_ledger_row *older = &look_kit_ledger.rows[0];
    run_ledger_row *newest = &look_kit_ledger.rows[RUN_LEDGER_ROWS - 1];
    one = card == RUN_PHASE_FAILED ? *open_fullest(card, RUN_STAGE_HARVEST, RUN_PATCH_WHY_UNCHECKED)
                                   : *open_fullest(card, card == RUN_PHASE_PUBLISHED ? RUN_STAGE_NONE : RUN_STAGE_PUBLISH,
                                                   card == RUN_PHASE_PUBLISHED ? 0 : RUN_WHY_CONTENT);
    for (uint32_t index = 0; index < RUN_LEDGER_ROWS; index++) {
        look_kit_ledger.rows[index] = one;
        look_kit_ledger.rows[index].run_id = UINT64_MAX - RUN_LEDGER_ROWS + index;
        look_kit_ledger.rows[index].phase = RUN_PHASE_READY;
    }
    look_kit_ledger.used = RUN_LEDGER_ROWS;
    look_kit_ledger.limit = RUN_RUNS_MAX;
    newest->phase = card;
    older->phase = beside;
    if (beside == RUN_PHASE_HARVESTING) {
        older->stage = RUN_STAGE_HARVEST;
        older->reason = RUN_PATCH_WHY_CONTAINER;
    }
    look_kit_view.run_id = newest->run_id;
    if (card == RUN_PHASE_PUBLISHED) add_pull(newest);
}

static size_t most_beside(uint8_t card) {
    static const uint8_t besides[] = {RUN_PHASE_PREPARING, RUN_PHASE_RUNNING, RUN_PHASE_HARVESTING};
    size_t most = 0;
    for (size_t index = 0; index < sizeof besides; index++) {
        open_beside(card, besides[index]);
        size_t words = draw() ? words_of_components() + words_of_data() : FRAME_TEXT_BYTES;
        most = words > most ? words : most;
        look_kit_view.verb = RUN_VERB_START;
        look_kit_view.answer = RUN_ANSWER_BUSY;
        look_kit_view.refused_issue = look_kit_ledger.rows[0].issue;
        words = draw() ? words_of_components() + words_of_data() : FRAME_TEXT_BYTES;
        most = words > most ? words : most;
    }
    return most;
}

static void t_every_card_beside_a_working_run_leaves_room(ctest_t *test) {
    for (uint8_t card = RUN_PHASE_PREPARING; card <= RUN_PHASE_DISCARDED; card++) {
        CHECK(test, most_beside(card) + LOG_SHARE + LABEL_REPAIR <= FRAME_TEXT_BYTES);
    }
}

static bool is_bound_well(core_str_t json, const char *mark, const char *text_key, const char *number_key) {
    core_str_t start = core_str_from_cstr(mark);
    for (size_t place = core_str_find(json, start); place != CORE_NPOS; place = core_str_find(json, start)) {
        json = (core_str_t){json.ptr + place + start.len, json.len - place - start.len};
        bool whole = core_str_starts_with(json, core_str_from_cstr("/"));
        bool number = number_key != NULL && core_str_starts_with(json, core_str_from_cstr(number_key));
        if (!whole && !number && !core_str_starts_with(json, core_str_from_cstr(text_key))) return false;
    }
    return true;
}

static size_t check_bound(ctest_t *test, const a2ui_view_comp_t *comp) {
    size_t said = 0;
    for (size_t each = 0; each < comp->prop_count; each++) {
        const a2ui_view_prop_t *prop = &surface.mem.props[comp->prop_start + each];
        if (!is_said(prop->key)) continue;
        CHECK(test, is_bound_well(prop->json, "\"@path\":\"", "t\"", NULL));
        CHECK(test, is_bound_well(prop->json, "${", "t}", "id}"));
        if (core_str_find(prop->json, core_str_from_cstr("{\"@path\":\"t\"}")) != CORE_NPOS) said++;
    }
    return said;
}

static void t_a_row_says_only_what_is_counted(ctest_t *test) {
    size_t said = 0;
    (void)open_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    CHECK(test, draw());
    for (size_t index = 0; index < surface.comp_count; index++) {
        const a2ui_view_comp_t *comp = &surface.mem.comps[index];
        if (!core_str_starts_with(comp->comp_id, core_str_from_cstr("disk_"))) said += check_bound(test, comp);
    }
    CHECK(test, said > 0u);
}

CTEST_SUITE("run_room",
            {"a_row_says_only_what_is_counted", t_a_row_says_only_what_is_counted},
            {"a_patch_page_leaves_room_for_its_rows", t_a_patch_page_leaves_room_for_its_rows},
            {"every_answer_leaves_that_room", t_every_answer_leaves_that_room},
            {"every_end_of_a_run_leaves_that_room", t_every_end_of_a_run_leaves_that_room},
            {"every_refusal_leaves_that_room", t_every_refusal_leaves_that_room},
            {"every_failed_publish_leaves_that_room", t_every_failed_publish_leaves_that_room},
            {"earlier_runs_leave_room_too", t_earlier_runs_leave_room_too},
            {"earlier_runs_that_failed_leave_room_too", t_earlier_runs_that_failed_leave_room_too},
            {"a_second_working_run_leaves_room_too", t_a_second_working_run_leaves_room_too},
            {"the_fullest_screen_leaves_room_for_the_log", t_the_fullest_screen_leaves_room_for_the_log},
            {"every_card_beside_a_working_run_leaves_room", t_every_card_beside_a_working_run_leaves_room})
