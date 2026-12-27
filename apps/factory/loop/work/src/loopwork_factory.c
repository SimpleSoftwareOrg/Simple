#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"

enum { LOOPWORK_FACTORY_SECONDS = 65, LOOPWORK_REFUSES = 1, LOOPWORK_BLOBS = 8, LOOPWORK_WISH_BYTES = 32768, LOOPWORK_HEX = 16, LOOPWORK_SAID_BYTES = 128 };

static void loopwork_wish_number(json_writer_t *writer, const char *name, int64_t number) {
    if (number == 0) return;
    json_w_key(writer, core_str_from_cstr(name));
    json_w_i64(writer, number);
}

static bool loopwork_write_wish(const loopwork_wish *wish, core_buf_t *into) {
    json_writer_t writer;
    (void)json_w_init(&writer, into);
    json_w_begin_object(&writer);
    loopwork_wish_number(&writer, "run", wish->run);
    loopwork_wish_number(&writer, "issue", wish->issue);
    loopwork_wish_number(&writer, "minutes", wish->minutes);
    loopwork_wish_number(&writer, "project", wish->project);
    if (wish->note.len > 0) {
        json_w_key(&writer, core_str_from_cstr("note"));
        json_w_string(&writer, wish->note);
    }
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool loopwork_no_answer(loopwork *work, const char *action) {
    core_buf_t into;
    char text[LOOPWORK_SAID_BYTES];
    const int32_t code = work->answer.code;
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, "factory-call ");
    looptext_put(&into, action);
    looptext_put(&into, code < 0 ? " was ended by signal " : " ended with ");
    core_buf_put_u64(&into, (uint64_t)(code < 0 ? -(int64_t)code : code));
    return loopwork_fail(work, core_buf_cstr(&into), core_str_trim(work->answer.err));
}

bool loopwork_factory(loopwork *work, const char *action, const loopwork_wish *wish) {
    loopcommand *command = &work->command;
    core_buf_t into;
    (void)core_buf_init(&into, work->line, LOOPWORK_WISH_BYTES);
    if (!loopwork_write_wish(wish, &into)) return loopwork_fail(work, "the wish is too long", core_str_from_cstr(action));
    loopcommand_begin(command, work->conf.text[LOOPCONF_FACTORY_CALL], LOOPWORK_FACTORY_SECONDS);
    loopcommand_add_words(command, "--dir");
    loopcommand_add(command, work->conf.text[LOOPCONF_FACTORY_DIR]);
    loopcommand_add(command, core_str_from_cstr(action));
    loopcommand_add(command, core_buf_str(&into));
    if (!loopcommand_run(work->world, command, &work->answer)) return loopwork_fail(work, "factory-call", work->answer.err);
    work->answer.out = core_str_trim(work->answer.out);
    if (work->answer.code != 0 && work->answer.code != LOOPWORK_REFUSES) return loopwork_no_answer(work, action);
    return looptext_whole(work->answer.out) || loopwork_fail(work, "the answer of the factory is not text", core_str_from_cstr(action));
}

uint64_t loopwork_started(const loopwork *work) {
    core_str_t out = work->answer.out;
    uint64_t run = 0;
    if (work->answer.code != 0 || !looptext_take(&out, "run ") || !looptext_take_number(&out, &run)) return 0;
    return looptext_begins(out, " started") ? run : 0;
}

bool loopwork_look_at(loopwork *work, int64_t run) {
    const loopwork_wish wish = {.run = run};
    work->seen = false;
    if (!loopwork_factory(work, "run", &wish)) return false;
    if (work->answer.code != 0) return true;
    if (!looptext_copy(work->view_text, sizeof work->view_text, work->answer.out)) {
        return loopwork_fail(work, "the answer of the factory is too long", (core_str_t){NULL, 0});
    }
    loopread_run((core_str_t){work->view_text, work->answer.out.len}, &work->view);
    work->seen = true;
    return true;
}

looprules_kind loopwork_ending(const loopwork *work) {
    return work->seen ? looprules_ending(&work->view) : LOOPRULES_LOST;
}

static bool loopwork_is_digest(const char *name, core_str_t bytes) {
    static const char digits[] = "0123456789abcdef";
    uint8_t digest[SHA256_BYTES];
    if (!sha256_of(bytes.ptr, bytes.len, digest)) return false;
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        if (name[2u * index] != digits[digest[index] / LOOPWORK_HEX]) return false;
        if (name[2u * index + 1u] != digits[digest[index] % LOOPWORK_HEX]) return false;
    }
    return true;
}

static bool loopwork_take_patch(loopwork *work, const ports_kfs_t *files, const ports_kfs_dirent_t *entry) {
    const core_str_t name = {entry->name, entry->name_len};
    size_t length = 0;
    if (name.len != 2u * SHA256_BYTES || entry->size != work->view.bytes) return false;
    if (!core_str_starts_with(name, work->view.hash)) return false;
    if (files->ops->read_all(files->ctx, name, work->patch, sizeof work->patch, &length) != PORTS_KFS_OK) return false;
    if (length != entry->size || !loopwork_is_digest(entry->name, (core_str_t){work->patch, length})) return false;
    work->patch_bytes = length;
    return looptext_copy(work->digest, sizeof work->digest, name);
}

bool loopwork_find_patch(loopwork *work) {
    const core_str_t folder = work->conf.text[LOOPCONF_BLOBS];
    ports_kfs_t files;
    bool more = false;
    uint32_t count = 0;
    ports_kfs_dirent_t *entries = NULL;
    work->digest[0] = '\0';
    work->patch_bytes = 0;
    if (work->view.hash.len == 0) return true;
    entries = core_arena_alloc(loopwork_arena(work, LOOPWORK_SMALL), LOOPWORK_BLOBS * sizeof *entries, _Alignof(ports_kfs_dirent_t));
    if (entries == NULL || !work->world->ops->open(work->world->context, folder, &files)) return loopwork_fail(work, "cannot open", folder);
    if (files.ops->list(files.ctx, work->view.hash, entries, LOOPWORK_BLOBS, &count, &more) != PORTS_KFS_OK) {
        return loopwork_fail(work, "cannot list", folder);
    }
    for (uint32_t index = 0; index < count; index++) {
        if (loopwork_take_patch(work, &files, &entries[index])) return true;
    }
    return true;
}
