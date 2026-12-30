#include "lib/drv/boxgroup/tests/boxgroupkit.h"
#include "lib/sim/testfit/testfit.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

typedef struct boxgroupkit_place {
    boxgroupkit_folder *folder;
    const char *file;
} boxgroupkit_place;

const char boxgroupkit_parent[] = "/groups/work";
const char boxgroupkit_box[] = "/groups/work/c1-e1-a7";
const boxgroup_limits boxgroupkit_limits = {
    .memory_bytes = 67108864, .written_bytes = 5000000, .disk_operations = 300, .processes = 40, .cpu_weight = 25, .disk_major = 259, .disk_minor = 3,
};

static boxgroupkit kit;

boxgroupkit *boxgroupkit_world(void) {
    return &kit;
}

boxgroupkit_folder *boxgroupkit_find(const char *path) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        if (path[0] != '\0' && strcmp(kit.folders[place].path, path) == 0) {
            return &kit.folders[place];
        }
    }
    return NULL;
}

static boxgroupkit_place split(const char *path) {
    static char folder[BOXGROUPKIT_PATH];
    char *slash;
    (void)snprintf(folder, sizeof folder, "%s", path);
    slash = strrchr(folder, '/');
    if (slash == NULL) {
        return (boxgroupkit_place){NULL, path};
    }
    *slash = '\0';
    return (boxgroupkit_place){boxgroupkit_find(folder), path + (slash - folder) + 1};
}

static bool is_below(const char *inner, const char *outer) {
    size_t length = strlen(outer);
    return strncmp(inner, outer, length) == 0 && inner[length] == '/';
}

static bool is_refused(const char *path) {
    return kit.refused_path != NULL && strcmp(kit.refused_path, path) == 0;
}

bool boxgroupkit_add(const char *path, uint32_t programs) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        boxgroupkit_folder *folder = &kit.folders[place];
        if (folder->path[0] == '\0') {
            memset(folder, 0, sizeof *folder);
            (void)snprintf(folder->path, sizeof folder->path, "%s", path);
            folder->programs = programs;
            kit.made++;
            folder->born = kit.made;
            folder->events = "low 0\nhigh 0\nmax 0\noom 0\noom_kill 0\noom_group_kill 0\n";
            return true;
        }
    }
    return false;
}

static int64_t kit_make(void *ctx, const char *path) {
    (void)ctx;
    if (is_refused(path)) {
        return kit.refusal;
    }
    if (boxgroupkit_find(path) != NULL) {
        return -EEXIST;
    }
    if (split(path).folder == NULL) {
        return -ENOENT;
    }
    return boxgroupkit_add(path, 0) ? 0 : -ENOSPC;
}

static bool has_inner(const boxgroupkit_folder *folder) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        if (is_below(kit.folders[place].path, folder->path)) {
            return true;
        }
    }
    return false;
}

static int64_t kit_remove(void *ctx, const char *path) {
    boxgroupkit_folder *folder = boxgroupkit_find(path);
    (void)ctx;
    if (kit.remove_refusal < 0) {
        return kit.remove_refusal;
    }
    if (folder == NULL) {
        return -ENOENT;
    }
    if (folder->programs > 0 || folder->caller || has_inner(folder)) {
        return -EBUSY;
    }
    folder->path[0] = '\0';
    return 0;
}

static void kill_below(const char *path) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        boxgroupkit_folder *folder = &kit.folders[place];
        if (strcmp(folder->path, path) == 0 || is_below(folder->path, path)) {
            kit.caller_was_killed = kit.caller_was_killed || folder->caller;
            folder->killed += folder->programs;
            folder->programs = kit.kill_is_slow ? folder->programs : 0;
        }
    }
}

static void step_into(boxgroupkit_folder *into) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        kit.folders[place].caller = false;
    }
    into->caller = true;
}

static int64_t hand_down(boxgroupkit_folder *folder, const char *controller) {
    size_t used = strlen(folder->handed);
    if (folder->programs > 0 || folder->caller) {
        return -EBUSY;
    }
    if (strstr(kit.controllers, controller) == NULL) {
        return -ENOENT;
    }
    (void)snprintf(folder->handed + used, sizeof folder->handed - used, "%s ", controller);
    return 0;
}

static bool has_file(const char *path, const char *file) {
    static const char *const names[] = {"memory", "cpu", "io", "pids"};
    const boxgroupkit_folder *above = split(path).folder;
    for (size_t place = 0; place < sizeof names / sizeof names[0]; place++) {
        size_t length = strlen(names[place]);
        if (strncmp(file, names[place], length) == 0 && file[length] == '.') {
            return above != NULL && strstr(above->handed, names[place]) != NULL;
        }
    }
    return false;
}

static int64_t keep_text(boxgroupkit_folder *folder, const char *file, const char *text) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FILES; place++) {
        boxgroupkit_file *kept = &folder->files[place];
        size_t used = strlen(kept->text);
        if (kept->name[0] == '\0' || strcmp(kept->name, file) == 0) {
            (void)snprintf(kept->name, sizeof kept->name, "%s", file);
            (void)snprintf(kept->text + used, sizeof kept->text - used, "%s%s", used > 0 ? ";" : "", text);
            return 0;
        }
    }
    return -ENOSPC;
}

static int64_t take_text(boxgroupkit_place spot, const char *text) {
    if (strcmp(spot.file, "cgroup.procs") == 0) {
        step_into(spot.folder);
        return strcmp(text, "0") == 0 ? 0 : -EINVAL;
    }
    if (strcmp(spot.file, "cgroup.kill") == 0) {
        kill_below(spot.folder->path);
        return strcmp(text, "1") == 0 ? 0 : -EINVAL;
    }
    if (strcmp(spot.file, "cgroup.subtree_control") == 0) {
        return text[0] == '+' ? hand_down(spot.folder, text + 1) : -EINVAL;
    }
    return has_file(spot.folder->path, spot.file) ? keep_text(spot.folder, spot.file, text) : -EACCES;
}

static int64_t kit_write(void *ctx, const char *path, core_str_t text) {
    static char words[BOXGROUPKIT_WORDS];
    boxgroupkit_place spot = split(path);
    int64_t taken;
    (void)ctx;
    if (is_refused(path)) {
        return kit.refusal;
    }
    if (spot.folder == NULL || text.len >= sizeof words) {
        return -ENOENT;
    }
    memcpy(words, text.ptr, text.len);
    words[text.len] = '\0';
    taken = take_text(spot, words);
    return taken < 0 ? taken : (int64_t)text.len;
}

static int64_t kit_read(void *ctx, const char *path, char *bytes, size_t capacity) {
    boxgroupkit_place spot = split(path);
    const char *text;
    (void)ctx;
    if (is_refused(path)) {
        return kit.refusal;
    }
    if (spot.folder == NULL) {
        return -ENOENT;
    }
    text = strcmp(spot.file, "memory.events") == 0 ? spot.folder->events : kit.controllers;
    if (strlen(text) > capacity) {
        return -EINVAL;
    }
    memcpy(bytes, text, strlen(text));
    return (int64_t)strlen(text);
}

static int64_t kit_list(void *ctx, const char *path, char *name, size_t capacity) {
    (void)ctx;
    if (is_refused(path)) {
        return kit.refusal;
    }
    if (boxgroupkit_find(path) == NULL) {
        return -ENOENT;
    }
    if (kit.listed.len > 0 && kit.listed.len <= capacity) {
        memcpy(name, kit.listed.ptr, kit.listed.len);
        return (int64_t)kit.listed.len;
    }
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        const char *inner = kit.folders[place].path;
        if (is_below(inner, path) && strchr(inner + strlen(path) + 1, '/') == NULL) {
            return snprintf(name, capacity, "%s", inner + strlen(path) + 1);
        }
    }
    return 0;
}

const boxgroup_sys boxgroupkit_sys = {kit_make, kit_remove, kit_write, kit_read, kit_list};

boxgroup *boxgroupkit_begin(const char *controllers, bool must) {
    memset(&kit, 0, sizeof kit);
    kit.controllers = controllers;
    kit.group.config.must = must;
    testfit_sure(boxgroupkit_add(boxgroupkit_parent, 0));
    boxgroupkit_find(boxgroupkit_parent)->caller = true;
    return boxgroupkit_again();
}

boxgroup *boxgroupkit_again(void) {
    const attemptfile_key key = {.seq = 7, .cluster = 1, .epoch = 1};
    const boxgroup_config config = {&boxgroupkit_sys, &kit, core_str_from_cstr(boxgroupkit_parent), boxgroupkit_limits, kit.group.config.must};
    return boxgroup_init(&kit.group, &config, &key) ? &kit.group : NULL;
}

const boxgroupkit_folder *boxgroupkit_start_program(void) {
    static boxgroupkit_folder then;
    boxgroupkit_folder *folder = boxgroupkit_find(boxgroupkit_caller());
    folder->programs++;
    then = *folder;
    return &then;
}

void boxgroupkit_programs_end(void) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        kit.folders[place].programs = 0;
    }
}

const char *boxgroupkit_text(const boxgroupkit_folder *folder, const char *file) {
    for (uint32_t place = 0; folder != NULL && place < BOXGROUPKIT_FILES; place++) {
        if (strcmp(folder->files[place].name, file) == 0) {
            return folder->files[place].text;
        }
    }
    return "";
}

const char *boxgroupkit_caller(void) {
    for (uint32_t place = 0; place < BOXGROUPKIT_FOLDERS; place++) {
        if (kit.folders[place].caller && kit.folders[place].path[0] != '\0') {
            return kit.folders[place].path;
        }
    }
    return "";
}
