#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/shell/tests/shell_kit.h"

enum { FUZZ_CHANGES = 20, FUZZ_LAYOUTS = 4, FUZZ_STEPS_MAX = 64 };

static const char *const fuzz_changes[FUZZ_CHANGES] = {
    "screen new",  "screen copy", "screen close",  "screen name",   "screen open 1", "screen open 2", "screen open 3",
    "screen open 8", "undo",      "undo",          "standard",      "close cost",    "close runs",    "add alarms",
    "add cost",    "open cost",   "add runs",      "move cost left runs", "tiles cost", "phone cost 0"};
static const char *const fuzz_layouts[FUZZ_LAYOUTS] = {"tabs(runs,cost)", "tabs(cost)", "row(500:tabs(runs),500:tabs(alarms))", "tabs(gone,runs)"};
static const char *const fuzz_names[SHELL_SCREENS_MAX] = {"n0", "n1", "n2", "n3", "n4", "n5", "n6", "n7"};
static shell_screen fuzz_before_rows[SHELL_SCREENS_MAX];
static layout fuzz_tree;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_screens(const shell_screens *screens) {
    require(screens->count >= 1 && screens->count <= SHELL_SCREENS_MAX && screens->open < screens->count);
    require(screens->closed_at == 0 || (screens->count < SHELL_SCREENS_MAX && screens->closed_at - 1 <= screens->count));
    for (uint32_t index = 0; index < screens->count; index++) {
        const shell_screen *screen = &screens->rows[index];
        require(layout_read(&fuzz_tree, layouthistory_text(&screen->history)) == LAYOUT_OK);
        require(strlen(screen->name) >= 1 && strlen(screen->name) <= SHELL_NAME_MAX);
        require(!screen->look || screen->own);
        for (uint32_t other = 0; other < index; other++) require(strcmp(screen->name, screens->rows[other].name) != 0);
    }
}

static void follow(shell_kit *kit, uint8_t seed) {
    kit->standard_count = 1 + seed % SHELL_SCREENS_MAX;
    for (uint32_t index = 0; index < kit->standard_count; index++) {
        const char *name = fuzz_names[(index + seed / 32u) % SHELL_SCREENS_MAX];
        kit->standards[index] = (shell_standard){.key = core_str_from_cstr(name), .name = core_str_from_cstr(name)};
        kit->standards[index].layout = core_str_from_cstr(fuzz_layouts[(index + seed / 8u) % FUZZ_LAYOUTS]);
    }
    require(shell_kit_follow());
}

static void step(shell_kit *kit, uint8_t seed) {
    uint32_t revision = kit->screens.revision;
    uint32_t before_count = kit->screens.count;
    shell_said before_said = kit->screens.said;
    const char *change = fuzz_changes[seed % FUZZ_CHANGES];
    shell_rc told;
    memcpy(fuzz_before_rows, kit->screens.rows, before_count * sizeof *fuzz_before_rows);
    told = seed % FUZZ_CHANGES == 3 ? shell_kit_name(fuzz_names[seed / FUZZ_CHANGES % SHELL_SCREENS_MAX]) : shell_kit_change(change);
    if (told == SHELL_DONE) require(kit->screens.revision == revision + 1);
    else require(kit->screens.revision == revision && kit->screens.count == before_count && kit->screens.said == before_said);
    if (told != SHELL_DONE) require(memcmp(kit->screens.rows, fuzz_before_rows, before_count * sizeof *fuzz_before_rows) == 0);
}

static void check_show(bool anew) {
    require(shell_kit_show() == A2UI_VIEW_OK);
    if (anew) require(shell_kit_can_be_sent_anew());
}

static void press_without_screens(shell_kit *kit, core_str_t line, uint8_t seed) {
    require(!shell_begin(&kit->screens, &(shell_standards){.rows = kit->standards}, NULL));
    require(shell_kit_wish(line, 0) == SHELL_REFUSED);
    require(shell_kit_change(fuzz_changes[seed % FUZZ_CHANGES]) == SHELL_REFUSED && kit->screens.count == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    shell_kit *kit = shell_kit_begin();
    size_t limit = size < FUZZ_STEPS_MAX ? size : FUZZ_STEPS_MAX;
    for (size_t index = 0; index < limit; index++) {
        uint32_t before_revision = kit->screens.revision;
        bool followed = data[index] % 8 == 7;
        if (followed) follow(kit, data[index]);
        else step(kit, data[index]);
        if (followed || kit->screens.revision != before_revision) check_screens(&kit->screens);
        kit->page.phone = data[index] % 5 == 0;
        kit->entries[1].broken = data[index];
        if ((index & 3u) == 3u) check_show(false);
    }
    if (size > 0) (void)shell_kit_wish((core_str_t){.ptr = (const char *)data, .len = size}, kit->screens.revision);
    check_screens(&kit->screens);
    kit->page.alarm = (core_str_t){.ptr = (const char *)data, .len = size};
    check_show(true);
    if (size > 0) press_without_screens(kit, (core_str_t){.ptr = (const char *)data, .len = size}, data[0]);
    return 0;
}
