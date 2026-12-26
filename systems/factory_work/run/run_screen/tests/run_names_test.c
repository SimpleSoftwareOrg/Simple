#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/run_parts/run_parts.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OUT_BYTES = 65536, NAMES_MOST = 64, NAME_BYTES = 64, MARK_BYTES = 64, OLDEST_RUN = 990, OLDER_RUN = 995 };

enum { PLAIN_BUTTONS = 12, ISSUES = 2, EARLIER = 2, EARLIER_BUTTONS = 3, RUNS = 9, LISTS = 5, FILES_LISTED = 3 };

enum { FOLDERS = 9, DISK_LISTS = 3, GARBAGE_LISTED = 7 };

static a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
static a2ui_view_prop_t props[RUN_SCREEN_PROPS];
static a2ui_view_data_t data[RUN_SCREEN_DATA];
static char text[RUN_SCREEN_TEXT];
static a2ui_view_surface_t surface;
static a2ui_view_scratch_t scratch;
static char page[OUT_BYTES];
static char names[NAMES_MOST][NAME_BYTES];
static uint32_t used;

static bool emit_page(void) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {comps, props, data, text};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &surface, .scratch = &scratch};
    core_buf_t out;
    (void)core_buf_init(&out, page, sizeof page);
    (void)a2ui_view_init(&surface, &caps, &mem);
    return run_screen_render(&request) == A2UI_VIEW_OK && a2ui_view_emit_full(&surface, &scratch, &out) == A2UI_VIEW_OK;
}

static void copy_until(char *into, const char *from, const char *ends) {
    size_t length = from == NULL ? 0u : strcspn(from, ends);
    length = length < NAME_BYTES - 1u ? length : NAME_BYTES - 1u;
    if (length > 0u) (void)memcpy(into, from, length);
    into[length] = '\0';
}

static const char *after(const char *from, const char *mark) {
    const char *place = from == NULL ? NULL : strstr(from, mark);
    return place == NULL ? NULL : place + strlen(mark);
}

static const char *part_of(const char *node_id, const char *kind) {
    core_buf_t mark;
    char room[NAME_BYTES * 2];
    (void)core_buf_init(&mark, room, sizeof room);
    core_buf_put_str(&mark, core_str_from_cstr("{\"id\":\""));
    core_buf_put_str(&mark, core_str_from_cstr(node_id));
    core_buf_put_str(&mark, core_str_from_cstr(kind));
    return after(page, core_buf_cstr(&mark));
}

static void add_name(const char *pattern, const char *number) {
    size_t length = strcspn(pattern, "$");
    if (used == NAMES_MOST) return;
    copy_until(names[used], pattern, "$");
    if (pattern[length] == '$') copy_until(names[used] + length, number, "\"");
    used++;
}

static void add_rows(const char *pattern, const char *list) {
    core_buf_t mark;
    char room[MARK_BYTES];
    (void)core_buf_init(&mark, room, sizeof room);
    core_buf_put_str(&mark, core_str_from_cstr("\""));
    core_buf_put_str(&mark, core_str_from_cstr(list));
    core_buf_put_str(&mark, core_str_from_cstr("\":[{\"id\":\""));
    for (const char *row = after(page, core_buf_cstr(&mark)); row != NULL; row = after(row, core_buf_cstr(&mark))) add_name(pattern, row);
}

static const char *label_text(const char *child) {
    static const char bound[] = "\",\"component\":\"Text\",\"text\":{\"@path\":\"/stop\"";
    const char *fixed = part_of(child, "\",\"component\":\"Text\",\"text\":\"");
    if (fixed != NULL || part_of(child, bound) == NULL) return fixed;
    return after(page, "\"stop\":\"");
}

static void add_issues(const char *pattern) {
    static const char start[] = "{\"id\":\"";
    const char *row = after(page, "\"issues\":[");
    while (row != NULL && strncmp(row, start, sizeof start - 1u) == 0) {
        add_name(pattern, row + sizeof start - 1u);
        row = after(row, "\"}");
        if (row != NULL) row += *row == ',' ? 1 : 0;
    }
}

static void add_button(const char *node_id, const char *child) {
    static const char given[] = "\",\"@accessibility\":{\"label\":{\"@call\":\"formatString\",\"args\":{\"value\":\"";
    static const char earlier[] = "earlier_";
    const char *list = node_id + strlen("earlier_");
    char label[NAME_BYTES];
    char pattern[NAME_BYTES];
    const char *rest = child + strcspn(child, "\"");
    bool named = strncmp(rest, given, sizeof given - 1u) == 0;
    copy_until(label, child, "\"");
    copy_until(pattern, named ? rest + sizeof given - 1u : label_text(label), "\"");
    if (strncmp(node_id, "patch_", strlen("patch_")) == 0 || strncmp(node_id, "disk_", strlen("disk_")) == 0) return;
    if (strncmp(node_id, "issue_", strlen("issue_")) == 0) add_issues(pattern);
    else if (strncmp(node_id, earlier, sizeof earlier - 1u) == 0) add_rows(pattern, list);
    else if (strcmp(node_id, "other_log") == 0) add_rows(pattern, "other");
    else if (strcmp(node_id, "other_stop") == 0) add_rows("Stop run ${id}", "stop");
    else add_name(pattern, "");
}

static void read_names(void) {
    static const char middle[] = "\",\"component\":\"Button\",\"child\":\"";
    char node_id[NAME_BYTES];
    used = 0;
    for (const char *place = after(page, "{\"id\":\""); place != NULL; place = after(place, "{\"id\":\"")) {
        const char *rest = place + strcspn(place, "\"");
        copy_until(node_id, place, "\"");
        if (strncmp(rest, middle, sizeof middle - 1u) == 0) add_button(node_id, rest + sizeof middle - 1u);
    }
}

static uint32_t times(const char *name) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < used; index++) found += strcmp(names[index], name) == 0 ? 1u : 0u;
    return found;
}

static void open_three_of_one_issue(void) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    look_kit_list("576\tREADME: name the licence\n577\tSay hello\n", ISSUES);
    look_kit_ledger.rows[1] = *row;
    look_kit_ledger.rows[2] = *row;
    look_kit_ledger.rows[0].run_id = OLDEST_RUN;
    look_kit_ledger.rows[1].run_id = OLDER_RUN;
    look_kit_ledger.used = EARLIER + 1;
}

static void t_every_button_has_a_name_of_its_own(ctest_t *test) {
    open_three_of_one_issue();
    CHECK(test, emit_page());
    read_names();
    CHECK_EQ_U64(test, used, PLAIN_BUTTONS + ISSUES + EARLIER * EARLIER_BUTTONS);
    for (uint32_t index = 0; index < used; index++) {
        CHECK(test, names[index][0] != '\0');
        CHECK_EQ_U64(test, times(names[index]), 1u);
    }
}

static void t_a_button_in_a_row_says_its_number(ctest_t *test) {
    static const char *const want[] = {"Start 576", "Start 577", "Publish 990", "Discard 990", "Retry 990", "Publish 995", "Discard 995", "Retry 995"};
    open_three_of_one_issue();
    CHECK(test, emit_page());
    read_names();
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) CHECK_EQ_U64(test, times(want[index]), 1u);
}

static void t_the_buttons_of_the_card_keep_plain_names(ctest_t *test) {
    static const char *const want[] = {"Start", "Reload issues", "Stop", "Publish\xE2\x80\xA6", "Discard", "Discard\xE2\x80\xA6",
                                       "Retry", "Patch", "Agent says", "Disks"};
    open_three_of_one_issue();
    CHECK(test, emit_page());
    read_names();
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) CHECK_EQ_U64(test, times(want[index]), 1u);
}

static void t_two_working_runs_have_two_stop_names(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_RUNNING);
    look_kit_ledger.rows[1] = *row;
    look_kit_ledger.rows[0].run_id = OLDER_RUN;
    look_kit_ledger.used = 2;
    look_kit_ledger.limit = RUN_RUNS_MAX;
    CHECK(test, emit_page());
    read_names();
    CHECK_EQ_U64(test, times("Stop run 995"), 1u);
    CHECK_EQ_U64(test, times("Stop run 1000"), 1u);
    CHECK_EQ_U64(test, times("Log of run 995"), 1u);
    CHECK_EQ_U64(test, times("Stop"), 0u);
}

static core_str_t value_of(core_str_t path) {
    for (size_t index = 0; index < surface.data_count; index++) {
        if (core_str_eq(surface.mem.data[index].path, path)) return surface.mem.data[index].json;
    }
    return (core_str_t){NULL, 0};
}

static core_str_t value_in_disk(core_str_t name) {
    core_str_t json = value_of(core_str_from_cstr("/disk"));
    size_t place = core_str_find(json, name);
    if (place == CORE_NPOS) return core_str_from_cstr("[]");
    json = (core_str_t){json.ptr + place + name.len + 2u, json.len - place - name.len - 2u};
    return (core_str_t){json.ptr, core_str_find(json, core_str_from_cstr("]")) + 1u};
}

static core_str_t list_at(core_str_t path) {
    size_t head = strlen("/disk/");
    if (!core_str_starts_with(path, core_str_from_cstr("/disk/"))) return value_of(path);
    return value_in_disk((core_str_t){path.ptr + head, path.len - head});
}

static bool ids_differ(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        for (uint32_t other = 0; other < index; other++) {
            if (strcmp(names[index], names[other]) == 0) return false;
        }
    }
    return true;
}

static bool has_ids(core_str_t list, uint32_t *items) {
    static const char start[] = "{\"id\":\"";
    uint32_t depth = 0;
    *items = 0;
    for (size_t place = 0; place < list.len; place++) {
        core_str_t rest = {list.ptr + place, list.len - place};
        if (rest.ptr[0] == '}') depth--;
        if (rest.ptr[0] != '{') continue;
        if (!core_str_starts_with(rest, core_str_from_cstr(start)) || rest.ptr[sizeof start - 1u] == '"') return false;
        if (depth == 0u && *items < NAMES_MOST) {
            copy_until(names[*items], rest.ptr + sizeof start - 1u, "\"");
            (*items)++;
        }
        depth++;
    }
    return ids_differ(*items);
}

static uint32_t check_lists(ctest_t *test) {
    static const char bound[] = "{\"path\":\"/";
    uint32_t filled = 0;
    for (size_t index = 0; index < surface.prop_count; index++) {
        core_str_t json = surface.mem.props[index].json;
        uint32_t items = 0;
        if (!core_str_starts_with(json, core_str_from_cstr(bound))) continue;
        core_str_t path = {json.ptr + sizeof bound - 2u, strcspn(json.ptr + sizeof bound - 2u, "\"")};
        CHECK(test, list_at(path).len >= 2u && has_ids(list_at(path), &items));
        filled += items > 0u ? 1u : 0u;
    }
    return filled;
}

static void t_every_item_of_every_list_has_an_id_of_its_own(ctest_t *test) {
    run_ledger_row *row = look_kit_open(RUN_PHASE_READY);
    uint32_t files = 0;
    row->files = NAMES_MOST;
    look_kit_rows("M 1 2 a.c\nM 1 2 a.c\n");
    look_kit_list("576\tREADME: name the licence\n577\tSay hello\n", ISSUES);
    for (uint32_t index = RUNS - 1u; index > 0u; index--) {
        look_kit_ledger.rows[index] = *row;
        look_kit_ledger.rows[index].run_id += index;
    }
    look_kit_ledger.used = RUNS;
    look_kit_view.run_id = look_kit_ledger.rows[RUNS - 1u].run_id;
    CHECK(test, emit_page());
    CHECK(test, has_ids(value_of(core_str_from_cstr("/files")), &files) && files == FILES_LISTED);
    CHECK_EQ_U64(test, check_lists(test), LISTS - 1u);
    look_kit_ledger.rows[0].phase = RUN_PHASE_RUNNING;
    look_kit_ledger.limit = RUN_RUNS_MAX;
    CHECK(test, emit_page());
    CHECK_EQ_U64(test, check_lists(test), LISTS);
}

static void t_every_row_of_the_disk_page_has_one_too(ctest_t *test) {
    uint32_t items = 0;
    (void)look_kit_open(RUN_PHASE_FREE);
    look_kit_place(0, LOOK_KIT_GIB, RUN_DISK_BELOW);
    look_kit_place(1, LOOK_KIT_GIB, RUN_DISK_BELOW);
    for (uint32_t place = 0; place < FOLDERS; place++) look_kit_folder(place, DISK_LABEL_GARBAGE, LOOK_KIT_SECOND);
    look_kit_open_disks();
    CHECK(test, emit_page());
    CHECK_EQ_U64(test, check_lists(test), DISK_LISTS);
    CHECK(test, has_ids(list_at(core_str_from_cstr("/disk/rows")), &items));
    CHECK_EQ_U64(test, items, GARBAGE_LISTED);
}

static bool is_at_rest(const char *path, size_t len) {
    static const char *const rest[] = {"id", "/issue", "/minutes", "/steps", "/patch/run", "/patch/back", "/patch/next", "/patch/what"};
    for (size_t index = 0; index < sizeof rest / sizeof rest[0]; index++) {
        if (strlen(rest[index]) == len && memcmp(rest[index], path, len) == 0) return true;
    }
    return false;
}

static bool names_only_values_at_rest(const char *action) {
    static const char opening[] = "\"@path\":\"";
    for (const char *found = strstr(action, opening); found != NULL; found = strstr(found, opening)) {
        found += sizeof opening - 1u;
        if (!is_at_rest(found, strcspn(found, "\""))) return false;
    }
    return true;
}

static uint32_t actions_at_rest(ctest_t *test, const run_screen_part *part) {
    uint32_t actions = 0;
    for (uint32_t index = 0; index < part->count; index++) {
        if (strcmp(part->props[index].key, "action") != 0) continue;
        CHECK(test, names_only_values_at_rest(part->props[index].json));
        actions++;
    }
    return actions;
}

static void t_no_action_holds_a_value_that_changes_by_itself(ctest_t *test) {
    uint32_t actions = 0;
    const run_screen_part *part = run_screen_part_at(0);
    for (uint32_t index = 1; part != NULL; part = run_screen_part_at(index++)) actions += actions_at_rest(test, part);
    CHECK(test, actions > 20u);
    CHECK(test, !names_only_values_at_rest("{\"context\":{\"run\":{\"@path\":\"id\"},\"time\":{\"@path\":\"/time\"}}}"));
}

CTEST_SUITE("run_names",
            {"no_action_holds_a_value_that_changes_by_itself", t_no_action_holds_a_value_that_changes_by_itself},
            {"every_row_of_the_disk_page_has_one_too", t_every_row_of_the_disk_page_has_one_too},
            {"every_button_has_a_name_of_its_own", t_every_button_has_a_name_of_its_own},
            {"a_button_in_a_row_says_its_number", t_a_button_in_a_row_says_its_number},
            {"the_buttons_of_the_card_keep_plain_names", t_the_buttons_of_the_card_keep_plain_names},
            {"two_working_runs_have_two_stop_names", t_two_working_runs_have_two_stop_names},
            {"every_item_of_every_list_has_an_id_of_its_own", t_every_item_of_every_list_has_an_id_of_its_own})
