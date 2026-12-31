#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/starter/src/starter_parts.h"
#include "lib/base/core/units.h"
#include "lib/fmt/sha256/sha256.h"

enum { FOLDER_MODE = 0700, NOTE_MODE = 0600, LOCK_WAIT_MS = 500, KEY_BYTES = 8, BYTE_BITS = 8, SHORTEST_FOLDER = sizeof "/a" - 1 };

static const char note_name[] = "run";
static const char boot_path[] = "/proc/sys/kernel/random/boot_id";

uint64_t starter_now(starter *self) {
    const ports_clock_t steady = posix_clock_port(&self->clock);
    return steady.ops->now_ms(steady.ctx);
}

starter_act starter_act_now(starter *self, uint64_t who, const char *reason) {
    const ports_wall_t wall = posix_wall_port(&self->clock);
    ports_wall_time_t utc;
    starter_act act = {.who = who, .reason = reason};
    if (wall.ops->now_utc(wall.ctx, &utc) == PORTS_WALL_OK && utc.sec > 0) act.time_ms = (uint64_t)utc.sec * CORE_MILLIS_PER_SECOND + utc.ms;
    return act;
}

void starter_says(starter *self, const char *text, const char *more) {
    core_buf_t into;
    CORE_BUF_START(&into, self->said);
    core_buf_put_str(&into, core_str_from_cstr(text));
    if (more != NULL) core_buf_put_str(&into, core_str_from_cstr(more));
    (void)fprintf(stderr, "starter: %s\n", self->said);
}

bool starter_path(starter *self, char path[STARTER_PATH], const char *one, const char *two) {
    core_buf_t into;
    core_buf_start(&into, path, STARTER_PATH);
    core_buf_put_str(&into, core_str_from_cstr(self->folder));
    core_buf_put_char(&into, '/');
    core_buf_put_str(&into, core_str_from_cstr(one));
    core_buf_put_str(&into, core_str_from_cstr(two));
    return !core_buf_overflow(&into);
}

static bool open_folder(starter *self, posix_fs_t *files, const char *one, const char *two) {
    char path[STARTER_PATH];
    return starter_path(self, path, one, two) &&
           posix_fs_open(files, &posix_fs_sys_libc, NULL, (posix_fs_dir_t){path, FOLDER_MODE}) == PORTS_KFS_OK;
}

static bool take_lock(starter *self) {
    const ports_lock_t lock = pflock_port(&self->lock);
    char path[STARTER_PATH];
    if (!starter_path(self, path, "lock", "")) return false;
    return lock.ops->acquire(lock.ctx, core_str_from_cstr(path), starter_now(self) + LOCK_WAIT_MS) == PORTS_LOCK_OK;
}

static uint64_t key_of(core_str_t folder) {
    uint8_t digest[SHA256_BYTES] = {0};
    uint64_t key = 0;
    sha256_must(folder.ptr, folder.len, digest);
    for (size_t index = 0; index < KEY_BYTES; index++) key = key << BYTE_BITS | digest[index];
    return key;
}

static void read_boot(char boot[STARTER_BOOT]) {
    FILE *stream = fopen(boot_path, "rb");
    size_t bytes = 0;
    if (stream != NULL) {
        bytes = fread(boot, 1, STARTER_BOOT - 1, stream);
        (void)fclose(stream);
    }
    boot[bytes] = '\0';
    boot[strcspn(boot, "\n")] = '\0';
}

bool starter_same_boot(const starter *self) {
    char boot[STARTER_BOOT];
    read_boot(boot);
    return boot[0] != '\0' && strcmp(boot, self->note.boot) == 0;
}

void starter_boot_now(starter *self) {
    read_boot(self->note.boot);
}

bool starter_note_keep(starter *self) {
    const ports_kfs_t files = posix_fs_port(&self->folders[0]);
    core_buf_t into;
    core_str_t text;
    core_buf_start(&into, self->scratch, STARTER_NOTE_BYTES);
    if (!starter_note_write(&self->note, &into)) return false;
    text = core_buf_str(&into);
    return files.ops->replace(files.ctx, core_str_from_cstr(note_name), (ports_bytes_t){text.ptr, text.len}, NOTE_MODE) == PORTS_KFS_OK;
}

static bool note_load(starter *self) {
    const ports_kfs_t files = posix_fs_port(&self->folders[0]);
    size_t bytes = 0;
    const ports_kfs_err_t said =
        files.ops->read_all(files.ctx, core_str_from_cstr(note_name), (ports_room_t){self->scratch, STARTER_NOTE_BYTES}, &bytes);
    self->note_missing = said == PORTS_KFS_E_NOT_FOUND;
    self->note_whole = false;
    if (said == PORTS_KFS_OK) {
        self->note_whole =
            starter_note_read((core_str_t){self->scratch, bytes}, &self->note, self->scratch + STARTER_NOTE_BYTES);
    }
    return said == PORTS_KFS_OK || said == PORTS_KFS_E_NOT_FOUND || said == PORTS_KFS_E_TOO_BIG;
}

static void open_shelves(starter *self) {
    starter_shelf *app = &self->shelves[0];
    for (uint32_t index = 0; index <= self->setup.system_count; index++) {
        starter_shelf_open(&self->shelves[index], posix_fs_port(&self->folders[index + STARTER_APP_FOLDER]));
    }
    const bool ran = self->note.run > 0 || (!self->note_whole && !self->note_missing);
    if (app->book.count == 0 && ran) app->whole = false;
    if (!app->whole) starter_says(self, "the store of the program is damaged: nothing in it is changed", NULL);
}

static bool open_folders(starter *self) {
    if (!open_folder(self, &self->folders[STARTER_APP_FOLDER], "app", "")) return false;
    for (uint32_t index = 0; index < self->setup.system_count; index++) {
        if (!starter_name_fits(core_str_from_cstr(self->setup.systems[index]))) return false;
        if (!open_folder(self, &self->folders[index + STARTER_SYSTEM_FOLDERS], "system-", self->setup.systems[index])) return false;
    }
    return true;
}

static bool folder_fits(core_str_t name) {
    return name.len >= SHORTEST_FOLDER && name.len < STARTER_FOLDER && name.ptr[0] == '/';
}

bool starter_load(starter *self, const char *folder) {
    const core_str_t name = core_str_from_cstr(folder);
    if (!pflock_init_real(&self->lock) || !folder_fits(name)) return false;
    memcpy(self->folder, name.ptr, name.len);
    if (!posix_clock_init_real(&self->clock)) return false;
    if (posix_fs_open(&self->folders[0], &posix_fs_sys_libc, NULL, (posix_fs_dir_t){self->folder, FOLDER_MODE}) != PORTS_KFS_OK) return false;
    if (!take_lock(self) || !open_folders(self) || !note_load(self)) return false;
    open_shelves(self);
    self->key = key_of(name);
    if (self->note.key == 0) self->note.key = self->key;
    return true;
}

void starter_unload(starter *self) {
    const ports_lock_t lock = pflock_port(&self->lock);
    for (uint32_t index = 0; index < sizeof self->folders / sizeof self->folders[0]; index++) {
        if (self->folders[index].is_open) posix_fs_close(&self->folders[index]);
    }
    if (lock.ops->held(lock.ctx)) (void)lock.ops->release(lock.ctx);
}

starter_shelf *starter_shelf_of(starter *self, core_str_t name) {
    for (uint32_t index = 0; index < self->setup.system_count; index++) {
        if (core_str_eq(core_str_from_cstr(self->setup.systems[index]), name)) return &self->shelves[index + 1u];
    }
    return NULL;
}
