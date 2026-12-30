#include <string.h>

#include "tools/whatships/whatships.h"

int whatships_order(core_str_t one, core_str_t other) {
    const size_t shorter = one.len < other.len ? one.len : other.len;
    const int bytes = shorter == 0 ? 0 : memcmp(one.ptr, other.ptr, shorter);
    if (bytes != 0) return bytes;
    return one.len < other.len ? -1 : one.len > other.len;
}

static int order_of_apps(const whatships_app *before, const whatships_app *after) {
    if (after == NULL) return -1;
    return before == NULL ? 1 : whatships_order(before->name, after->name);
}

static int order_of_parts(const whatships_part *before, const whatships_part *after) {
    int systems;
    if (after == NULL) return -1;
    if (before == NULL) return 1;
    systems = whatships_order(before->system, after->system);
    return systems != 0 ? systems : whatships_order(before->label, after->label);
}

static void add_folder(whatships_change *change, core_str_t label) {
    core_str_t folder;
    core_str_t name;
    (void)core_str_split_once(label, core_str_from_cstr(":"), &folder, &name);
    for (uint32_t index = 0; index < change->folder_count; index++) {
        if (core_str_eq(change->folders[index], folder)) return;
    }
    change->folders_changed++;
    if (change->folder_count == WHATSHIPS_FOLDERS) return;
    if (whatships_is_module(folder)) change->modules++;
    change->folders[change->folder_count] = folder;
    change->marks[change->folder_count] = whatships_marks_of(whatships_mark_table, whatships_mark_count, folder);
    change->folder_count++;
}

static void add_system(whatships_change *change, core_str_t system) {
    const uint32_t count = change->system_count;
    if (change->program == WHATSHIPS_SAME || core_str_eq(system, core_str_from_cstr("-"))) return;
    if (count > 0 && core_str_eq(change->systems[count - 1u], system)) return;
    if (count == 2 * WHATSHIPS_SYSTEMS) return;
    change->systems[count] = system;
    change->system_count++;
}

static const whatships_part *part_at(const whatships_shot *shot, const whatships_app *app, uint32_t place) {
    return app == NULL || place >= app->count ? NULL : &shot->parts[app->first + place];
}

static void compare_parts(const whatships_walk *walk, whatships_change *change) {
    uint32_t at_before = 0;
    uint32_t at_after = 0;
    const whatships_part *before = part_at(walk->before, change->before, 0);
    const whatships_part *after = part_at(walk->after, change->after, 0);
    while (before != NULL || after != NULL) {
        const int sign = order_of_parts(before, after);
        const whatships_part *part = sign <= 0 ? before : after;
        if (sign != 0 || memcmp(&before->digest, &after->digest, sizeof before->digest) != 0) {
            add_system(change, part->system);
            add_folder(change, part->label);
        }
        if (sign <= 0) at_before++;
        if (sign >= 0) at_after++;
        before = part_at(walk->before, change->before, at_before);
        after = part_at(walk->after, change->after, at_after);
    }
}

static whatships_program program_of(const whatships_app *before, const whatships_app *after) {
    if (before == NULL) return WHATSHIPS_NEW;
    if (after == NULL) return WHATSHIPS_GONE;
    return memcmp(&before->digest, &after->digest, sizeof before->digest) == 0 ? WHATSHIPS_SAME : WHATSHIPS_CHANGED;
}

bool whatships_next(whatships_walk *walk, whatships_change *change) {
    const whatships_app *before = walk->at_before < walk->before->app_count ? &walk->before->apps[walk->at_before] : NULL;
    const whatships_app *after = walk->at_after < walk->after->app_count ? &walk->after->apps[walk->at_after] : NULL;
    int sign;
    if (before == NULL && after == NULL) return false;
    sign = order_of_apps(before, after);
    memset(change, 0, sizeof *change);
    if (sign <= 0) {
        change->before = before;
        walk->at_before++;
    }
    if (sign >= 0) {
        change->after = after;
        walk->at_after++;
    }
    change->program = program_of(change->before, change->after);
    compare_parts(walk, change);
    return true;
}
