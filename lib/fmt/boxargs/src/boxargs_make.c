#include "lib/fmt/boxargs/boxargs.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/boxargs/src/boxargs_check.h"

#define BOXARGS_COUNT(list) (sizeof(list) / sizeof((list)[0]))

enum { BOXARGS_FIRST_FILTER = 3 };

static char *const boxargs_walls[] = {
    "bwrap",      "--unshare-user", "--unshare-pid", "--unshare-ipc", "--unshare-uts", "--unshare-net", "--uid",      "1000", "--gid", "1000",
    "--hostname", "box",            "--cap-drop",    "ALL",           "--new-session", "--die-with-parent", "--clearenv", "--proc", "/proc",
};
static char *const boxargs_seal[] = {"--remount-ro", "/", "--chdir"};

_Static_assert((size_t)BOXARGS_WORDS > BOXARGS_COUNT(boxargs_walls) + BOXARGS_COUNT(boxargs_seal) + 4u * (size_t)BOXARGS_MOUNTS
                                           + 3u * (size_t)BOXARGS_PAIRS + (size_t)BOXARGS_COMMAND + 4u,
               "the longest list and its end fit");

static void boxargs_add(boxargs_list *list, char *word) {
    list->words[list->count] = word;
    list->count++;
}

static void boxargs_add_all(boxargs_list *list, char *const *words, size_t count) {
    for (size_t place = 0; place < count; place++) {
        boxargs_add(list, words[place]);
    }
}

static void boxargs_add_number(boxargs_list *list, char *number, uint64_t value) {
    core_buf_t into;
    if (core_buf_init(&into, number, BOXARGS_NUMBER_BYTES)) {
        core_buf_put_u64(&into, value);
    }
    boxargs_add(list, number);
}

static void boxargs_add_mount(boxargs_list *list, const boxargs_mount *mount, char *number) {
    if (mount->access == BOXARGS_MEMORY) {
        boxargs_add(list, "--size");
        boxargs_add_number(list, number, mount->size);
        boxargs_add(list, "--tmpfs");
    } else {
        boxargs_add(list, mount->access == BOXARGS_WRITABLE ? "--bind" : "--ro-bind");
        boxargs_add(list, mount->from);
    }
    boxargs_add(list, mount->to);
}

static void boxargs_add_box(boxargs_list *list, const boxargs *box, const boxargs_order *order) {
    boxargs_add_all(list, boxargs_walls, BOXARGS_COUNT(boxargs_walls));
    for (uint32_t place = 0; place < box->mount_count; place++) {
        boxargs_add_mount(list, &box->mounts[order->mounts[place]], list->numbers[place]);
    }
    for (uint32_t place = 0; place < box->pair_count; place++) {
        const boxargs_pair *pair = &box->pairs[order->pairs[place]];
        boxargs_add(list, "--setenv");
        boxargs_add(list, pair->name);
        boxargs_add(list, pair->value);
    }
    boxargs_add_all(list, boxargs_seal, BOXARGS_COUNT(boxargs_seal));
    boxargs_add(list, box->work);
}

static boxargs_refusal boxargs_command_count(char *const *command, size_t *count) {
    *count = 0;
    if (command == NULL || command[0] == NULL || command[0][0] == '\0') {
        return BOXARGS_NO_COMMAND;
    }
    while (*count < BOXARGS_COMMAND && command[*count] != NULL) {
        (*count)++;
    }
    return command[*count] == NULL ? BOXARGS_FINE : BOXARGS_TOO_MANY;
}

static boxargs_refusal boxargs_start_check(char *const *command, const int32_t *filter, size_t *count) {
    boxargs_refusal refusal = boxargs_command_count(command, count);
    return refusal == BOXARGS_FINE && filter != NULL && *filter < BOXARGS_FIRST_FILTER ? BOXARGS_NO_FILTER : refusal;
}

boxargs_refusal boxargs_make(boxargs_list *list, const boxargs *box, char *const *command, const int32_t *filter) {
    boxargs_order order;
    size_t count;
    boxargs_refusal refusal = boxargs_check(box, &order);
    memset(list, 0, sizeof *list);
    refusal = refusal == BOXARGS_FINE ? boxargs_start_check(command, filter, &count) : refusal;
    if (refusal != BOXARGS_FINE) {
        return refusal;
    }
    boxargs_add_box(list, box, &order);
    if (filter != NULL) {
        boxargs_add(list, "--seccomp");
        boxargs_add_number(list, list->numbers[BOXARGS_MOUNTS], (uint64_t)*filter);
    }
    boxargs_add(list, "--");
    boxargs_add_all(list, command, count);
    return BOXARGS_FINE;
}
