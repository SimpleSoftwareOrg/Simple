#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"

enum { GUARD_NAMES = 3 };

typedef struct guard_group {
    const char *mark;
    const char *words;
    uint32_t count;
    uint32_t names;
} guard_group;

static void say_group(core_buf_t *into, const run_screen_guard *guard, const guard_group *group) {
    core_str_t mark = core_str_from_cstr(group->mark);
    core_str_t rows = {.ptr = guard->text, .len = guard->bytes};
    core_str_t row;
    uint32_t said = 0;
    if (group->count == 0u) return;
    run_words_count(into, group->words, group->count, "");
    if (group->mark[0] == 'r') run_words_put(into, ", and the owner when one gets looser");
    while (said < group->names && core_str_split_once(rows, core_str_from_cstr("\n"), &row, &rows)) {
        if (!core_str_starts_with(row, mark)) continue;
        run_words_put(into, said == 0u ? ": " : ", ");
        run_screen_put_path(into, (core_str_t){.ptr = row.ptr + mark.len, .len = row.len - mark.len});
        said++;
    }
    if (said > 0u && said < group->count) run_words_count(into, ", and ", (uint64_t)group->count - said, " more");
    run_words_put(into, ". ");
}

static void say_files(core_buf_t *into, const run_screen_guard *guard) {
    uint32_t readers = guard->files > guard->owner_files ? (uint32_t)guard->files - guard->owner_files : 0u;
    uint32_t names = readers > 0u && guard->owner_files > 0u ? 1u : GUARD_NAMES;
    guard_group owner = {.mark = "owner ", .words = "The owner must agree on ", .count = guard->owner_files, .names = names};
    guard_group others = {.mark = "readers ", .words = "Two readers must agree on ", .count = readers, .names = names};
    if (guard->unread_files > 0u) run_words_count(into, "Names too long, look yourself at ", guard->unread_files, " more files. ");
    if (guard->files == 0u) return;
    run_words_put(into, "Protected files. ");
    say_group(into, guard, &owner);
    say_group(into, guard, &others);
}

void run_screen_say_guard(core_buf_t *into, const run_screen_sight *sight) {
    const run_screen_patch *patch = run_screen_shown_patch(sight);
    const run_screen_guard *guard;
    if (patch == NULL || !run_screen_patch_named(sight)) return;
    guard = run_screen_guard_of(sight->screen, patch->run_id);
    if (guard != NULL) say_files(into, guard);
    else run_words_put(into, "It is not known here whether this patch changes a protected file: look at the names of its files.");
}
