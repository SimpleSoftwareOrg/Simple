#include "lib/fmt/boxargs/tests/boxargskit.h"

#include <string.h>

#include "lib/base/core/buf.h"

#define BOXARGSKIT_COUNT(list) (sizeof(list) / sizeof((list)[0]))

typedef struct boxargskit_option {
    const char *word;
    size_t values;
    bool once;
    bool mounts;
} boxargskit_option;

static const boxargskit_option boxargskit_options[] = {
    {"--unshare-user", 0, true, false},
    {"--unshare-pid", 0, true, false},
    {"--unshare-ipc", 0, true, false},
    {"--unshare-uts", 0, true, false},
    {"--unshare-net", 0, true, false},
    {"--uid", 1, true, false},
    {"--gid", 1, true, false},
    {"--hostname", 1, true, false},
    {"--cap-drop", 1, true, false},
    {"--new-session", 0, true, false},
    {"--die-with-parent", 0, true, false},
    {"--clearenv", 0, true, false},
    {"--proc", 1, true, false},
    {"--remount-ro", 1, true, false},
    {"--chdir", 1, true, false},
    {"--ro-bind", 2, false, true},
    {"--bind", 2, false, true},
    {"--tmpfs", 1, false, true},
    {"--size", 1, false, false},
    {"--setenv", 2, false, false},
    {"--seccomp", 1, false, false},
};

void boxargskit_script(boxargs *box) {
    *box = (boxargs){
        .work = "/tree/lib",
        .limits = {60000, 60000, 2147483648, 256, 1024},
        .mounts = {
            {.from = "/srv/work/7/tree", .to = "/tree", .access = BOXARGS_WRITABLE},
            {.from = "/srv/work/7/history", .to = "/history", .access = BOXARGS_READ_ONLY},
            {.from = "/usr", .to = "/usr", .access = BOXARGS_READ_ONLY},
            {.to = "/tmp", .size = 268435456, .access = BOXARGS_MEMORY},
        },
        .pairs = {{"PATH", "/usr/bin"}, {"HOME", "/tmp"}},
        .mount_count = 4,
        .pair_count = 2,
    };
}

void boxargskit_step(boxargs *box) {
    *box = (boxargs){
        .work = "/step",
        .limits = {120000, 300000, 4294967296, 64, 256},
        .mounts = {
            {.from = "/srv/out/12", .to = "/step/out", .access = BOXARGS_WRITABLE},
            {.to = "/step/out/scratch", .size = 1048576, .access = BOXARGS_MEMORY},
            {.from = "/srv/tools/clang", .to = "/step-tools", .access = BOXARGS_READ_ONLY},
            {.from = "/srv/in/12", .to = "/step", .access = BOXARGS_READ_ONLY},
            {.from = "/srv/tools/headers", .to = "/step/include", .access = BOXARGS_READ_ONLY},
        },
        .pairs = {{"SOURCE_DATE_EPOCH", "0"}, {"NOTE", "--share-net"}, {"EMPTY", ""}},
        .mount_count = 5,
        .pair_count = 3,
    };
}

void boxargskit_bare(boxargs *box) {
    *box = (boxargs){
        .work = "/",
        .limits = {1, 1, 1, 1, 1},
        .mounts = {{.from = "/srv/one/program", .to = "/program", .access = BOXARGS_READ_ONLY}},
        .mount_count = 1,
    };
}

void boxargskit_turn(boxargs *box) {
    for (uint32_t low = 0, high = box->mount_count; low + 1u < high; low++) {
        boxargs_mount kept = box->mounts[low];
        high--;
        box->mounts[low] = box->mounts[high];
        box->mounts[high] = kept;
    }
    for (uint32_t low = 0, high = box->pair_count; low + 1u < high; low++) {
        boxargs_pair kept = box->pairs[low];
        high--;
        box->pairs[low] = box->pairs[high];
        box->pairs[high] = kept;
    }
}

static size_t boxargskit_option_of(const char *word) {
    size_t option = 0;
    while (option < BOXARGSKIT_COUNT(boxargskit_options) && strcmp(boxargskit_options[option].word, word) != 0) {
        option++;
    }
    return option;
}

size_t boxargskit_find(const boxargs_list *list, const char *option) {
    size_t place = 1;
    while (place < list->count && strcmp(list->words[place], "--") != 0 && strcmp(list->words[place], option) != 0) {
        size_t found = boxargskit_option_of(list->words[place]);
        place += found < BOXARGSKIT_COUNT(boxargskit_options) ? 1u + boxargskit_options[found].values : 1u;
    }
    return place < list->count && strcmp(list->words[place], option) == 0 ? place : 0u;
}

static bool boxargskit_all_once(const size_t *seen) {
    for (size_t option = 0; option < BOXARGSKIT_COUNT(boxargskit_options); option++) {
        if (boxargskit_options[option].once && seen[option] != 1u) {
            return false;
        }
    }
    return true;
}

bool boxargskit_is_sealed(const boxargs_list *list, size_t *mounts) {
    size_t seen[BOXARGSKIT_COUNT(boxargskit_options)] = {0};
    size_t place = 1;
    *mounts = 0;
    while (place < list->count && strcmp(list->words[place], "--") != 0) {
        size_t option = boxargskit_option_of(list->words[place]);
        if (option == BOXARGSKIT_COUNT(boxargskit_options)) {
            return false;
        }
        seen[option]++;
        *mounts += boxargskit_options[option].mounts ? 1u : 0u;
        place += 1u + boxargskit_options[option].values;
    }
    return place + 1u < list->count && list->words[list->count] == NULL && boxargskit_all_once(seen);
}

const char *boxargskit_lines(char text[BOXARGSKIT_TEXT], const boxargs_list *list) {
    core_buf_t into;
    if (!core_buf_init(&into, text, BOXARGSKIT_TEXT)) {
        return "";
    }
    for (uint32_t place = 0; place < list->count; place++) {
        core_buf_put_str(&into, core_str_from_cstr(list->words[place]));
        core_buf_put_char(&into, '\n');
    }
    return list->words[list->count] == NULL ? core_buf_cstr(&into) : "";
}
