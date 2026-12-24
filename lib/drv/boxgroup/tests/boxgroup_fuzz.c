#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/boxgroup/boxgroup.h"

enum { FUZZ_CALLS = 24, FUZZ_ACTIONS = 5, FUZZ_ERRORS = 8 };

typedef struct fuzz_world {
    const uint8_t *data;
    size_t size;
    size_t used;
    bool inside;
    bool gone;
    bool kill_text;
} fuzz_world;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const char parent[] = "/groups/work";
static const char folder[] = "/groups/work/c1-e1-a7";
static fuzz_world world;
static boxgroup group;

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t next(void) {
    return world.used < world.size ? world.data[world.used++] : 0;
}

static bool is_in(const char *path, const char *outer) {
    size_t length = strlen(outer);
    return strncmp(path, outer, length) == 0 && (path[length] == '\0' || path[length] == '/');
}

static bool climbs(const char *path) {
    size_t length = strlen(path);
    return strstr(path, "/../") != NULL || strstr(path, "/./") != NULL || strstr(path, "//") != NULL || path[length - 1u] == '/'
        || strcmp(path + length - 2u, "/.") == 0 || strcmp(path + length - 3u, "/..") == 0;
}

static void check_path(void *ctx, const char *path) {
    require(ctx == &world && is_in(path, parent) && !climbs(path));
    require(strlen(path) < BOXGROUP_PATH_BYTES);
}

static int64_t answer(int64_t good) {
    static const int64_t errors[FUZZ_ERRORS] = {-ENOENT, -EBUSY, -EEXIST, -EACCES, -EIO, -EAGAIN, -ENOSPC, -EINVAL};
    uint8_t choice = next();
    return choice < 200u ? good : errors[choice % FUZZ_ERRORS];
}

static int64_t fuzz_make(void *ctx, const char *path) {
    check_path(ctx, path);
    require(strcmp(path, folder) == 0 || strcmp(path, "/groups/work/keepers") == 0);
    return answer(0);
}

static int64_t fuzz_remove(void *ctx, const char *path) {
    int64_t result = answer(0);
    check_path(ctx, path);
    require(is_in(path, folder) && !world.inside);
    if (strcmp(path, folder) == 0) {
        world.gone = result == 0 || result == -ENOENT;
    }
    return result;
}

static int64_t fuzz_write(void *ctx, const char *path, core_str_t text) {
    size_t good = text.len;
    int64_t result = answer(0);
    check_path(ctx, path);
    require(text.len > 0 && memchr(text.ptr, '\n', text.len) == NULL);
    if (strcmp(path, "/groups/work/c1-e1-a7/cgroup.kill") == 0) {
        require(!world.inside);
    }
    if (result == 0 && strcmp(path, "/groups/work/c1-e1-a7/cgroup.procs") == 0) {
        world.inside = true;
    }
    if (result == 0 && strcmp(path, "/groups/work/keepers/cgroup.procs") == 0) {
        world.inside = false;
    }
    return result == 0 ? (int64_t)good : result;
}

static int64_t fuzz_fill(char *bytes, size_t capacity) {
    size_t length = next();
    for (size_t place = 0; place < length && place < capacity; place++) {
        bytes[place] = (char)next();
    }
    return length < capacity ? (int64_t)length : (int64_t)capacity;
}

static int64_t fuzz_read(void *ctx, const char *path, char *bytes, size_t capacity) {
    static const char plain[] = "oom 1\noom_kill ";
    int64_t got;
    size_t used = next() % 2u == 0 ? sizeof plain - 1u : 0u;
    check_path(ctx, path);
    memcpy(bytes, plain, used);
    got = fuzz_fill(bytes + used, capacity - used) + (int64_t)used;
    world.kill_text = got >= 10 && memcmp(bytes, "oom_kill ", 9) == 0;
    for (size_t place = 0; place + 10u < (size_t)got; place++) {
        world.kill_text = world.kill_text || memcmp(bytes + place, "\noom_kill ", 10) == 0;
    }
    return answer(got);
}

static int64_t fuzz_list(void *ctx, const char *path, char *name, size_t capacity) {
    int64_t result;
    check_path(ctx, path);
    require(is_in(path, folder));
    result = next() < 128u ? 0 : answer(fuzz_fill(name, capacity));
    if (result == -ENOENT && strcmp(path, folder) == 0) {
        world.gone = true;
        world.inside = false;
    }
    return result;
}

static void fuzz_open(void) {
    boxgroup_rc result = boxgroup_open(&group);
    require(result != BOXGROUP_OK || !group.config.must || (group.made && group.not_limited == 0));
    require(result == BOXGROUP_OK || result == BOXGROUP_WRONG_CALL || !group.opened);
}

static void fuzz_enter(void) {
    require(boxgroup_enter(&group) != BOXGROUP_OK || !group.made || world.inside);
}

static void fuzz_leave(void) {
    require(boxgroup_leave(&group) != BOXGROUP_OK || !world.inside);
}

static void fuzz_cause(void) {
    require(boxgroup_cause(&group) != ATTEMPTFILE_CAUSE_MEMORY || world.kill_text);
}

static void fuzz_close(void) {
    bool made = group.made;
    world.gone = false;
    require(boxgroup_close(&group) != BOXGROUP_OK || (!group.opened && !world.inside && (!made || world.gone)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const boxgroup_sys sys = {fuzz_make, fuzz_remove, fuzz_write, fuzz_read, fuzz_list};
    static void (*const actions[FUZZ_ACTIONS])(void) = {fuzz_open, fuzz_enter, fuzz_leave, fuzz_cause, fuzz_close};
    const attemptfile_key key = {.seq = 7, .cluster = 1, .epoch = 1};
    const boxgroup_limits limits = {UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT64_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX};
    boxgroup_config config = {&sys, &world, {parent, sizeof parent - 1u}, limits, false};
    world = (fuzz_world){.data = data, .size = size};
    config.must = next() % 2u == 1u;
    require(boxgroup_init(&group, &config, &key));
    for (uint32_t call = 0; call < FUZZ_CALLS && world.used < world.size; call++) {
        actions[next() % FUZZ_ACTIONS]();
    }
    return 0;
}
