#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_screen/tests/look_kit.h"

enum { OUT_BYTES = 65536, MARK_BYTES = 96, PAGES = 2 };

typedef struct page_room {
    a2ui_view_comp_t comps[RUN_SCREEN_COMPS];
    a2ui_view_prop_t props[RUN_SCREEN_PROPS];
    a2ui_view_data_t data[RUN_SCREEN_DATA];
    char words[RUN_SCREEN_TEXT];
} page_room;

static page_room rooms[PAGES];
static a2ui_view_surface_t pages[PAGES];
static uint32_t shown;
static a2ui_view_scratch_t scratch;
static char out_room[OUT_BYTES];
static core_buf_t out;

run_view look_kit_view;
run_ledger_book look_kit_ledger;
run_issues_book look_kit_issues;
disk_book look_kit_book;
disk_words_view look_kit_disk;
project_book look_kit_projects;
const run_screen_sight look_kit_sight = {.screen = &look_kit_view, .ledger = &look_kit_ledger, .issues = &look_kit_issues, .disk = &look_kit_disk,
                                         .projects = &look_kit_projects};

run_ledger_row *look_kit_open(uint8_t phase) {
    run_ledger_row *row = &look_kit_ledger.rows[0];
    memset(&look_kit_view, 0, sizeof look_kit_view);
    memset(&look_kit_ledger, 0, sizeof look_kit_ledger);
    memset(&look_kit_issues, 0, sizeof look_kit_issues);
    memset(&look_kit_disk, 0, sizeof look_kit_disk);
    disk_book_init(&look_kit_book);
    if (phase == RUN_PHASE_FREE) return row;
    look_kit_ledger.used = 1;
    *row = (run_ledger_row){.run_id = LOOK_KIT_RUN, .issue = LOOK_KIT_ISSUE, .phase = phase, .asked_us = LOOK_KIT_SECOND};
    look_kit_view.run_id = LOOK_KIT_RUN;
    look_kit_view.now_us = LOOK_KIT_SECOND;
    look_kit_view.guards[0].run_id = LOOK_KIT_RUN;
    return row;
}

void look_kit_two_projects(uint32_t repository_bytes) {
    memset(&look_kit_projects, 0, sizeof look_kit_projects);
    if (repository_bytes == 0u) return;
    look_kit_projects.count = 2;
    for (uint32_t index = 0; index < look_kit_projects.count; index++) {
        project_row *row = &look_kit_projects.rows[index];
        row->facts = (project_set){.project = index + 1u, .state = PROJECT_OPEN, .repository_bytes = testfit_u16(repository_bytes)};
        memset(row->repository, 'W', repository_bytes);
    }
}

void look_kit_list(const char *text, uint32_t count) {
    look_kit_issues.count = count;
    look_kit_issues.text_bytes = testfit_u32(strlen(text));
    memcpy(look_kit_issues.text, text, look_kit_issues.text_bytes);
}

void look_kit_rows(const char *rows) {
    run_screen_keep_rows(&look_kit_view, rows, testfit_u32(strlen(rows)));
}

run_screen_patch *look_kit_patch(uint32_t part, uint32_t parts) {
    run_ledger_row *row = &look_kit_ledger.rows[look_kit_ledger.used - 1u];
    run_screen_patch *patch = &look_kit_view.patch;
    row->patch_bytes = LOOK_KIT_BYTES;
    memset(row->patch, LOOK_KIT_FILL, sizeof row->patch);
    *patch = (run_screen_patch){.run_id = row->run_id, .key = LOOK_KIT_SECOND, .bytes = LOOK_KIT_BYTES, .part = part, .parts = parts,
                                .read = {.run_id = row->run_id, .parts = part + 1u}, .what = RUN_SHOW_PATCH, .open = 1};
    memcpy(patch->hash, row->patch, sizeof patch->hash);
    memcpy(patch->read.hash, row->patch, sizeof patch->read.hash);
    return patch;
}

void look_kit_place(uint8_t root, uint64_t free_bytes, uint8_t level) {
    disk_book_root *place = &look_kit_book.roots[root];
    look_kit_disk = (disk_words_view){.book = &look_kit_book, .now_us = LOOK_KIT_SECOND, .last_read_us = LOOK_KIT_SECOND, .watch = RUN_DISK_WATCH_ON};
    *place = (disk_book_root){.free = free_bytes, .size = UINT64_MAX, .seen_us = LOOK_KIT_SECOND, .path_bytes = 2, .state = RUN_DISK_STATE_WHOLE,
                              .level = level, .path = "/a"};
    place->path[1] = "abcdefgh"[root % DISK_BOOK_ROOTS];
}

void look_kit_folder(uint32_t place, uint8_t label, int64_t read_us) {
    disk_book_row *row = &look_kit_book.rows[place];
    *row = (disk_book_row){.number = place + 1u, .bytes = LOOK_KIT_GIB, .read_us = read_us, .name_bytes = 3, .label = label, .used = 1,
                           .state = read_us == 0 ? RUN_DISK_STATE_FOUND : RUN_DISK_STATE_WHOLE, .name = "box"};
    if (look_kit_book.used <= place) look_kit_book.used = place + 1u;
}

void look_kit_open_disks(void) {
    look_kit_view.patch.what = RUN_SHOW_DISK;
    look_kit_view.patch.open = 1;
}

static bool draws(uint32_t page) {
    a2ui_view_caps_t caps = {RUN_SCREEN_COMPS, RUN_SCREEN_PROPS, RUN_SCREEN_DATA, RUN_SCREEN_TEXT};
    a2ui_view_mem_t mem = {rooms[page].comps, rooms[page].props, rooms[page].data, rooms[page].words};
    uiscreens_draw request = {.state = &look_kit_sight, .bytes = sizeof look_kit_sight, .out = &pages[page], .scratch = &scratch};
    testfit_sure(a2ui_view_init(&pages[page], &caps, &mem) == A2UI_VIEW_OK);
    CORE_BUF_START(&out, out_room);
    return run_screen_render(&request) == A2UI_VIEW_OK;
}

bool look_kit_emits(void) {
    return draws(shown) && a2ui_view_emit_full(&pages[shown], &scratch, &out) == A2UI_VIEW_OK;
}

bool look_kit_turns(void) {
    uint32_t held = shown;
    shown = (shown + 1u) % PAGES;
    return draws(shown) && a2ui_view_emit_diff(&pages[held], &pages[shown], &scratch, &out) == A2UI_VIEW_OK;
}

bool look_kit_has(const char *part) {
    return strstr(core_buf_cstr(&out), part) != NULL;
}

static bool stands_before(const char *end, const char *head, core_str_t text, const char *tail) {
    char mark[MARK_BYTES];
    const char *place;
    core_buf_t want;
    CORE_BUF_START(&want, mark);
    core_buf_put_str(&want, core_str_from_cstr(head));
    core_buf_put_str(&want, text);
    core_buf_put_str(&want, core_str_from_cstr(tail));
    place = strstr(core_buf_cstr(&out), core_buf_cstr(&want));
    return place != NULL && place < end;
}

static bool is_known(core_str_t path, const char *end) {
    size_t from = path.len;
    while (from > 0u && path.ptr[from - 1u] != '/') from--;
    if (stands_before(end, "\"", (core_str_t){path.ptr + from, path.len - from}, "\":")) return true;
    return stands_before(end, "\"path\":\"", path, "\"");
}

bool look_kit_checks_known_values(bool paged) {
    static const char check[] = "\"@checks\":[";
    static const char path[] = "{\"@path\":\"";
    const char *parts = strstr(core_buf_cstr(&out), "\"updateComponents\"");
    const char *place = parts == NULL ? NULL : strstr(parts, check);
    if (place == NULL) return false;
    for (; place != NULL; place = strstr(place, check)) {
        place = strstr(place, path);
        if (place == NULL) return false;
        place += sizeof path - 1u;
        if (!paged && strncmp(place, "/patch/", strlen("/patch/")) == 0) continue;
        if (strncmp(place, "/again/", strlen("/again/")) == 0) continue;
        if (!is_known((core_str_t){place, strcspn(place, "\"")}, parts)) return false;
    }
    return true;
}

bool look_kit_values_lead(void) {
    const char *parts = strstr(core_buf_cstr(&out), "\"updateComponents\"");
    const char *value = strstr(core_buf_cstr(&out), "\"updateDataModel\"");
    return parts != NULL && value != NULL && value < parts && strstr(parts, "\"updateDataModel\"") == NULL;
}
