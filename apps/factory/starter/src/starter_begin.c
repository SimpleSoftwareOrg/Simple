#include <asm/fcntl.h>
#include <string.h>

#include "apps/factory/starter/src/starter_parts.h"

static const char own_words[] = "STARTER_";

bool starter_wanted(starter *self, verbook_digest *digest) {
    if (self->shelves[0].whole) return starter_shelf_current(&self->shelves[0], digest);
    *digest = self->note.digest;
    return self->note.run > 0;
}

static void put_path(const starter *self, core_buf_t *into, const char *system, const verbook_digest *digest) {
    core_buf_put_str(into, core_str_from_cstr(self->folder));
    core_buf_put_str(into, core_str_from_cstr(system == NULL ? "/app" : "/system-"));
    if (system != NULL) core_buf_put_str(into, core_str_from_cstr(system));
    core_buf_put_char(into, '/');
    starter_hex_put(into, digest);
}

static bool may_attach(starter *self, uint32_t index, verbook_digest *digest) {
    starter_shelf *shelf = &self->shelves[index + 1u];
    const starter_part *left = starter_part_find(&self->note.left, core_str_from_cstr(self->setup.systems[index]));
    if (!starter_shelf_current(shelf, digest)) return false;
    if (left != NULL && starter_same(&left->digest, digest)) return false;
    return verstore_look(&shelf->store, digest->bytes) == VERSTORE_WHOLE;
}

static uint32_t put_systems(starter *self, uint32_t used) {
    self->note.attached.count = 0;
    for (uint32_t index = 0; index < self->setup.system_count; index++) {
        const char *name = self->setup.systems[index];
        verbook_digest digest = {0};
        core_buf_t into;
        if (!may_attach(self, index, &digest)) continue;
        (void)core_buf_init(&into, self->system_words[index], STARTER_PATH);
        core_buf_put_str(&into, core_str_from_cstr("STARTER_SYSTEM_"));
        core_buf_put_str(&into, core_str_from_cstr(name));
        core_buf_put_char(&into, '=');
        put_path(self, &into, name, &digest);
        if (core_buf_overflow(&into) || !starter_part_put(&self->note.attached, core_str_from_cstr(name), &digest)) continue;
        self->environment[used] = self->system_words[index];
        used++;
    }
    return used;
}

static void put_run(starter *self) {
    core_buf_t into;
    (void)core_buf_init(&into, self->run_word, sizeof self->run_word);
    core_buf_put_str(&into, core_str_from_cstr("STARTER_RUN="));
    core_buf_put_u64(&into, self->note.key);
    core_buf_put_char(&into, '.');
    core_buf_put_u64(&into, self->note.run);
    memcpy(self->pipe_word, "STARTER_PIPE=3", sizeof "STARTER_PIPE=3");
}

static bool put_environment(starter *self) {
    uint32_t used = 0;
    for (char *const *word = self->setup.environment; *word != NULL; word++) {
        if (strncmp(*word, own_words, sizeof own_words - 1u) == 0) continue;
        if (used + STARTER_SYSTEMS + 3u >= STARTER_ENVIRONMENT) return false;
        self->environment[used] = *word;
        used++;
    }
    put_run(self);
    self->environment[used] = self->run_word;
    self->environment[used + 1u] = self->pipe_word;
    used = put_systems(self, used + 2u);
    self->environment[used] = NULL;
    return true;
}

static bool put_words(starter *self) {
    uint32_t used = 1;
    self->words[0] = self->program_path;
    for (char *const *word = self->setup.words; *word != NULL; word++) {
        if (used + 1u >= STARTER_WORDS) return false;
        self->words[used] = *word;
        used++;
    }
    self->words[used] = NULL;
    return true;
}

static bool fork_program(starter *self) {
    pproc_start_t start = {.program = self->program_path, .argv = self->words, .environment = self->environment};
    const starter_mark mark = {.key = self->note.key, .run = self->note.run};
    const int64_t folder = pproc_sys_libc.open(NULL, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    const bool good =
        folder >= 0 && pproc_int32_of(folder, &start.cwd_fd) && starter_program_begin(&self->program, &start, &mark);
    if (folder >= 0) (void)pproc_sys_libc.close(NULL, folder);
    return good;
}

static bool write_begin(starter *self) {
    starter_rest(&self->note);
    starter_boot_now(self);
    self->note.stage = STARTER_BEGINS;
    self->note.process = self->program.process > 0 ? (uint64_t)self->program.process : 0u;
    self->note.begun_ms = starter_now(self);
    if (starter_note_keep(self)) return true;
    starter_program_drop(&self->program);
    self->note.stage = STARTER_IDLE;
    return false;
}

static void launch(starter *self) {
    self->note.run++;
    if (!put_environment(self) || !put_words(self) || !fork_program(self) || !write_begin(self)) {
        starter_says(self, "nothing can be started now: too many words, no room, or no more processes", NULL);
        starter_wait(self, true);
        return;
    }
    if (!starter_program_release(&self->program)) {
        starter_judged(self, STARTER_NOT_BEGUN);
        return;
    }
    self->note.stage = STARTER_RUNS;
    if (!starter_note_keep(self)) starter_says(self, "the file run cannot be written", NULL);
    self->state = STARTER_LIVE;
    self->settled = false;
}

static verstore_state look_at(starter *self, const verbook_digest *digest) {
    starter_shelf *app = &self->shelves[0];
    core_buf_t path;
    (void)core_buf_init(&path, self->program_path, sizeof self->program_path);
    put_path(self, &path, NULL, digest);
    return app->whole ? verstore_look(&app->store, digest->bytes) : VERSTORE_WHOLE;
}

void starter_begin(starter *self) {
    verbook_digest digest = {0};
    verstore_state file;
    if (!starter_wanted(self, &digest)) {
        self->state = STARTER_STOPPED;
        starter_says(self, "there is no version here", NULL);
        return;
    }
    if (!starter_same(&digest, &self->note.digest)) self->note.proven = false;
    self->note.digest = digest;
    file = look_at(self, &digest);
    if (file == VERSTORE_WHOLE) {
        launch(self);
    } else if (file == VERSTORE_UNREAD) {
        starter_says(self, "the file of the version cannot be read", NULL);
        starter_wait(self, true);
    } else {
        starter_judged(self, STARTER_NOT_WHOLE);
    }
}
