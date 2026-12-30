#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "lib/io/ownroom/ownroom.h"

enum { ROOM_TRIES = 8, ROOM_NUMBERS = 4, MOVED_NAME_BYTES = 32, FOLDER_FLAGS = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC };

typedef struct room_sweep {
    int32_t room;
    uint32_t moved;
    bool has_gone_on;
} room_sweep;

static DIR *entries_of(int32_t folder) {
    int32_t again = openat(folder, ".", FOLDER_FLAGS);
    DIR *entries = again < 0 ? NULL : fdopendir(again);
    if (entries == NULL && again >= 0) (void)close(again);
    return entries;
}

static const char *next_name(DIR *entries) {
    for (const struct dirent *entry = readdir(entries); entry != NULL; entry = readdir(entries)) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) return entry->d_name;
    }
    return NULL;
}

static bool move_up(room_sweep *sweep, int32_t folder, const char *name) {
    char moved[MOVED_NAME_BYTES];
    struct stat found;
    do {
        sweep->moved++;
        (void)snprintf(moved, sizeof moved, "moved-%u", sweep->moved);
    } while (fstatat(sweep->room, moved, &found, AT_SYMLINK_NOFOLLOW) == 0);
    return renameat(folder, name, sweep->room, moved) == 0;
}

static void take_out(room_sweep *sweep, int32_t folder) {
    DIR *entries = entries_of(folder);
    if (entries == NULL) return;
    for (const char *name = next_name(entries); name != NULL; name = next_name(entries)) {
        bool is_gone = unlinkat(folder, name, 0) == 0 || unlinkat(folder, name, AT_REMOVEDIR) == 0;
        if (is_gone || move_up(sweep, folder, name)) sweep->has_gone_on = true;
    }
    (void)closedir(entries);
}

static bool take_away(room_sweep *sweep, const char *name) {
    if (unlinkat(sweep->room, name, 0) == 0) return true;
    int32_t inner = openat(sweep->room, name, FOLDER_FLAGS);
    if (inner >= 0) {
        take_out(sweep, inner);
        (void)close(inner);
    }
    return unlinkat(sweep->room, name, AT_REMOVEDIR) == 0;
}

static bool empty_once(room_sweep *sweep) {
    DIR *entries = entries_of(sweep->room);
    bool was_empty = true;
    if (entries == NULL) return false;
    for (const char *name = next_name(entries); name != NULL; name = next_name(entries)) {
        was_empty = false;
        if (take_away(sweep, name)) sweep->has_gone_on = true;
    }
    (void)closedir(entries);
    return was_empty;
}

static bool empty_folder(int32_t folder) {
    room_sweep sweep = {.room = folder, .has_gone_on = true};
    bool is_empty = false;
    while (!is_empty && sweep.has_gone_on) {
        sweep.has_gone_on = false;
        is_empty = empty_once(&sweep);
    }
    return is_empty;
}

static bool is_named(int32_t base, const char *name, int32_t folder) {
    struct stat held;
    struct stat named;
    return fstat(folder, &held) == 0 && fstatat(base, name, &named, AT_SYMLINK_NOFOLLOW) == 0
        && held.st_ino == named.st_ino && held.st_dev == named.st_dev && held.st_uid == geteuid();
}

static int32_t hold(int32_t base, const char *name) {
    int32_t folder = openat(base, name, FOLDER_FLAGS);
    if (folder < 0) return -1;
    if (flock(folder, LOCK_EX | LOCK_NB) == 0 && is_named(base, name, folder)) return folder;
    (void)close(folder);
    return -1;
}

static bool is_room_name(const char *name, const char *head) {
    size_t length = strlen(head);
    if (strncmp(name, head, length) != 0) return false;
    const char *rest = name + length;
    for (uint32_t number = 0u; number < ROOM_NUMBERS; number++) {
        size_t digits = strspn(rest, "0123456789");
        char behind = number + 1u < ROOM_NUMBERS ? '-' : '\0';
        if (digits == 0u || rest[digits] != behind) return false;
        rest += digits + 1u;
    }
    return true;
}

static void clear_one(int32_t base, const char *name) {
    int32_t folder = hold(base, name);
    if (folder < 0) return;
    if (empty_folder(folder)) (void)unlinkat(base, name, AT_REMOVEDIR);
    (void)close(folder);
}

static void clear_old(int32_t base, const char *head) {
    DIR *entries = entries_of(base);
    if (entries == NULL) return;
    for (const char *name = next_name(entries); name != NULL; name = next_name(entries)) {
        if (is_room_name(name, head)) clear_one(base, name);
    }
    (void)closedir(entries);
}

static void set_closed(ownroom *room) {
    memset(room, 0, sizeof *room);
    room->base = -1;
    room->folder = -1;
}

static bool make_room(ownroom *room, const char *head, uint32_t attempt) {
    struct timespec now;
    if (clock_gettime(CLOCK_REALTIME, &now) != 0) return false;
    int length = snprintf(room->name, sizeof room->name, "%s%ld-%lld-%ld-%u", head, (long)getpid(), (long long)now.tv_sec,
                          now.tv_nsec, attempt);
    if (length < 0 || length >= OWNROOM_NAME_BYTES || mkdirat(room->base, room->name, S_IRWXU) != 0) return false;
    room->folder = hold(room->base, room->name);
    if (room->folder < 0) (void)unlinkat(room->base, room->name, AT_REMOVEDIR);
    return room->folder >= 0;
}

static bool is_head(const char *head) {
    return head[0] != '\0' && head[0] != '.' && strchr(head, '/') == NULL;
}

bool ownroom_open(ownroom *room, const char *base, const char *head) {
    set_closed(room);
    if (base[0] != '/' || !is_head(head)) return false;
    room->base = open(base, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (room->base < 0) return false;
    clear_old(room->base, head);
    for (uint32_t attempt = 0u; attempt < ROOM_TRIES && !room->is_open; attempt++) {
        room->is_open = make_room(room, head, attempt);
    }
    int length = snprintf(room->path, sizeof room->path, "%s/%s", base, room->name);
    if (room->is_open && length > 0 && length <= OWNROOM_PATH_BYTES) return true;
    if (room->is_open) ownroom_end(room);
    else (void)close(room->base);
    return false;
}

bool ownroom_stands(const ownroom *room) {
    return room->is_open && is_named(room->base, room->name, room->folder);
}

bool ownroom_clear(const ownroom *room) {
    return room->is_open && empty_folder(room->folder);
}

void ownroom_end(ownroom *room) {
    if (!room->is_open) return;
    if (empty_folder(room->folder) && is_named(room->base, room->name, room->folder)) {
        (void)unlinkat(room->base, room->name, AT_REMOVEDIR);
    }
    (void)close(room->folder);
    (void)close(room->base);
    set_closed(room);
}
