#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_screen/tests/room_kit.h"

#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_say/run_say.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { LABEL_COPIES = 3, NUMBER_MOST = 20, ISSUE_DIGITS = 8, FILES_MOST = 64, PATH_FILL = 240, ROWS_FULL = 8, SAID_MESSAGES = 4, FULLEST_SAID = 22 };

enum { GUARD_FILES = 64, GUARD_NAME_ENDS = 130 };

enum { PULL_MOST = 99999999, FIRST_ISSUE = 99999900, TOTAL = 60000, PASSED = 50000, FAILED = 10000, QUARTER_S = 900 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char text[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static uint8_t route;
static a2ui_view_scratch_t scratch;

bool room_kit_draw(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, text};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    testfit_sure(a2ui_view_init(&surface, &caps, &mem) == A2UI_VIEW_OK);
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

static bool is_beside_the_field(core_str_t name) {
    static const char *const parts[] = {"patch_title", "patch_field", "patch_refused", "patch_held", "patch_warn",
                                        "patch_go_label", "patch_read_label", "/answer", "run_log"};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (is_key(name, parts[index])) return true;
    }
    return false;
}

static bool is_on_both(core_str_t name) {
    return is_key(name, "run_answer") || is_key(name, "run_log") || is_key(name, "/answer");
}

static bool is_drawn(core_str_t name) {
    bool paged = look_kit_view.patch.open != 0u;
    if (is_key(name, "run_title")) return on_the_page("\"run_head\"");
    if (core_str_starts_with(name, core_str_from_cstr("disk_")) || is_key(name, "/disk")) return false;
    if (paged && route == ROOM_KIT_NOTE && !is_beside_the_field(name)) return false;
    if (core_str_starts_with(name, core_str_from_cstr("patch_")) || is_key(name, "/patch")) return paged;
    return !paged || is_on_both(name);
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

bool room_kit_said(core_str_t key) {
    static const char *const keys[] = {"text", "title", "label", "value", "@accessibility"};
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
            if (room_kit_said(prop->key)) total += called(prop->json, digits_of(comp->comp_id)) * repeats(comp->comp_id) * copies(comp->comp_id);
        }
    }
    return total;
}

static size_t member_words(core_str_t json, const char *mark) {
    size_t place = core_str_find(json, core_str_from_cstr(mark));
    size_t past = place + strlen(mark);
    return place == CORE_NPOS ? 0u : to_the_end((core_str_t){json.ptr + past, json.len - past});
}

static size_t patch_beside_the_field(const a2ui_view_data_t *one) {
    if (route != ROOM_KIT_NOTE || !is_key(one->path, "/patch")) return 0;
    return member_words(one->json, "\"title\":\"") + member_words(one->json, "\"held\":\"");
}

static size_t words_of_data(void) {
    size_t total = 0;
    for (size_t index = 0; index < surface.data_count; index++) {
        const a2ui_view_data_t *one = &surface.mem.data[index];
        total += patch_beside_the_field(one);
        if (is_drawn(one->path)) total += is_list(one->path) ? drawn_of_rows(one->json) : quoted(one->json);
    }
    return total;
}

static void fill_issues(void) {
    static char list[RUN_ISSUES_TEXT_MAX + 1];
    core_buf_t rows;
    CORE_BUF_START(&rows, list);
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
    CORE_BUF_START(&rows, list);
    for (uint32_t index = 0; index < ROWS_FULL; index++) {
        core_buf_put_str(&rows, core_str_from_cstr("M+x 4000000000 4000000000 "));
        for (uint32_t place = 0; place < PATH_FILL; place++) core_buf_put_char(&rows, 'p');
        core_buf_put_char(&rows, '\n');
    }
    look_kit_rows(list);
}

static void fill_row(run_ledger_row *row) {
    row->issue = PULL_MOST;
    row->project = look_kit_projects.count;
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
}

run_ledger_row *room_kit_fullest(uint8_t phase, uint8_t stage, uint8_t reason) {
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
    fill_row(row);
    look_kit_view.log_count = RUN_OUTPUT_LINES_MAX;
    look_kit_view.total = UINT32_MAX;
    return row;
}

void room_kit_pull(run_ledger_row *row) {
    row->pull = PULL_MOST;
    row->pull_state = RUN_PULL_OPEN;
    row->merge = RUN_MERGE_CONFLICT;
    row->total = TOTAL;
    row->passed = PASSED;
    row->failed = FAILED;
}

run_ledger_said room_kit_said_at_most(uint32_t state) {
    return (run_ledger_said){.bytes = 1, .commands = UINT16_MAX, .failed = UINT16_MAX,
                             .status = (state / SAID_MESSAGES) & UINT8_MAX, .message = (state % SAID_MESSAGES) & UINT8_MAX};
}

void room_kit_title(run_ledger_row *row, const char *letter) {
    size_t size = strlen(letter);
    row->title_bytes = sizeof row->title / size * size & UINT16_MAX;
    for (size_t place = 0; place < row->title_bytes; place++) row->title[place] = letter[place % size];
}

static void fill_guard(uint64_t run_id) {
    run_screen_guard *guard = &look_kit_view.guards[0];
    *guard = (run_screen_guard){.run_id = run_id, .files = GUARD_FILES, .owner_files = GUARD_FILES / 2, .unread_files = GUARD_FILES,
                                .bytes = sizeof guard->text};
    memset(guard->text, 'W', sizeof guard->text);
    memcpy(guard->text, "owner ", strlen("owner "));
    memcpy(guard->text + GUARD_NAME_ENDS, "\nreaders ", strlen("\nreaders "));
    guard->text[sizeof guard->text - 1u] = '\n';
}

run_ledger_row *room_kit_fullest_patch(void) {
    run_screen_patch *patch;
    run_ledger_row *row = room_kit_fullest(RUN_PHASE_READY, RUN_STAGE_PUBLISH, RUN_WHY_CONTENT);
    row->run_id = INT64_MAX;
    look_kit_view.refused_run = INT64_MAX;
    look_kit_view.again_run = INT64_MAX;
    row->issue = FIRST_ISSUE;
    row->outcome = RUN_AGENT_QUOTA;
    row->said = room_kit_said_at_most(FULLEST_SAID);
    room_kit_title(row, "W");
    patch = look_kit_patch(ROOM_KIT_PARTS - 2u, ROOM_KIT_PARTS);
    patch->bytes = UINT32_MAX;
    patch->marked = UINT32_MAX;
    memset(patch->lines, UINT8_MAX, sizeof patch->lines);
    fill_guard(row->run_id);
    return row;
}

static size_t title_bytes(void) {
    core_str_t mark = core_str_from_cstr("\"title\":\"");
    for (size_t index = 0; index < surface.data_count; index++) {
        core_str_t rest = surface.mem.data[index].json;
        size_t place = core_str_find(rest, mark);
        if (!is_key(surface.mem.data[index].path, "/patch") || place == CORE_NPOS) continue;
        return to_the_end((core_str_t){rest.ptr + place + mark.len, rest.len - place - mark.len});
    }
    return 0;
}

size_t room_kit_words(uint8_t page) {
    size_t total;
    route = page;
    if (!room_kit_draw() || words_of_data() == 0u || words_of_components() == 0u) return ROOM_KIT_FRAME_BYTES;
    total = words_of_components() + words_of_data();
    return page == ROOM_KIT_NOTE ? total + title_bytes() + ROOM_KIT_TYPED_MOST : total;
}

const a2ui_view_surface_t *room_kit_surface(void) {
    return &surface;
}
