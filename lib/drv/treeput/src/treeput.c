#include "lib/drv/treeput/treeput.h"

#include <errno.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/treeput/src/treeput_parts.h"

enum { TREEPUT_HEX_BITS = 4, TREEPUT_HEX_MASK = 15 };

static const char treeput_in_work[] = "in work";
static const char treeput_whole[] = "whole";

static bool treeput_sys_changes(const treeput_sys *sys) {
    return sys->make != NULL && sys->write != NULL && sys->link != NULL && sys->move != NULL && sys->remove != NULL && sys->allow != NULL;
}

static bool treeput_sys_whole(const treeput_sys *sys) {
    return sys != NULL && treeput_sys_changes(sys) && sys->open != NULL && sys->close != NULL && sys->read != NULL && sys->list != NULL;
}

bool treeput_init(treeput *folder, const treeput_config *config) {
    if (folder == NULL || config == NULL || !treeput_sys_whole(config->sys) || config->folder < 0) return false;
    if (config->source.bytes == NULL || config->source.repository == NULL) return false;
    memset(folder, 0, sizeof *folder);
    folder->config = *config;
    folder->tree = -1;
    folder->above = -1;
    return true;
}

treeput_rc treeput_code(int64_t answer) {
    if (answer >= 0) return TREEPUT_OK;
    return answer == -ENOSPC || answer == -EDQUOT ? TREEPUT_NO_ROOM : TREEPUT_FAILED;
}

treeput_place treeput_outer(const treeput *folder, const char *name) {
    return (treeput_place){folder->config.folder, name};
}

static core_str_t treeput_note(const treeput *folder, const char *state, const uint8_t *digest, core_buf_t *text) {
    static const char figures[] = "0123456789abcdef";
    core_buf_put_str(text, core_str_from_cstr("treeput 1 "));
    core_buf_put_str(text, core_str_from_cstr(state));
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, folder->config.machine_start);
    core_buf_put_char(text, ' ');
    for (size_t place = 0; place < TREEROWS_DIGEST_BYTES; place++) {
        core_buf_put_char(text, figures[digest[place] >> TREEPUT_HEX_BITS]);
        core_buf_put_char(text, figures[digest[place] & TREEPUT_HEX_MASK]);
    }
    core_buf_put_char(text, '\n');
    return core_buf_str(text);
}

static bool treeput_holds(treeput *folder, const uint8_t *digest) {
    const treeput_config *config = &folder->config;
    const treeput_place note = treeput_outer(folder, "note");
    char expected[TREEPUT_NOTE_BYTES];
    char found[TREEPUT_NOTE_BYTES];
    core_buf_t text;
    const int64_t length = config->sys->read(config->sys_context, &note, found, sizeof found);
    if (length <= 0 || !core_buf_init(&text, expected, sizeof expected)) return false;
    return core_str_eq((core_str_t){found, (size_t)length}, treeput_note(folder, treeput_whole, digest, &text));
}

static treeput_rc treeput_write_note(treeput *folder, const char *state, const uint8_t *digest) {
    const treeput_place note = treeput_outer(folder, "note");
    const treerows_row plain = {.mode = TREEROWS_PLAIN};
    char bytes[TREEPUT_NOTE_BYTES];
    core_buf_t text;
    core_str_t line;
    treeput_rc result;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return TREEPUT_FAILED;
    line = treeput_note(folder, state, digest, &text);
    result = treeput_replace(folder, &note, &plain, line);
    if (result != TREEPUT_FAILED) return result;
    result = treeput_put_away(folder, &note);
    return result == TREEPUT_OK ? treeput_replace(folder, &note, &plain, line) : result;
}

static treeput_rc treeput_lay_anew(treeput *folder, const treerows_view *wanted) {
    static const treerows_view nothing = {.overlay = NULL};
    const treeput_config *config = &folder->config;
    const treeput_place tree = treeput_outer(folder, "tree");
    treeput_rc result = treeput_clear(folder);
    folder->report = (treeput_report){.anew = true};
    if (result == TREEPUT_OK) result = treeput_put_away(folder, &tree);
    if (result == TREEPUT_OK) result = treeput_code(config->sys->make(config->sys_context, &tree));
    return result == TREEPUT_OK ? treeput_step(folder, &nothing, wanted) : result;
}

static bool treeput_digests(const treerows_view *held, const treerows_view *wanted, uint8_t *before, uint8_t *after) {
    return wanted != NULL && treerows_digest(wanted, after) && (held == NULL || treerows_digest(held, before));
}

static treeput_rc treeput_change(treeput *folder, const treerows_view *held, const treerows_view *wanted) {
    const treeput_rc result = held != NULL ? treeput_step(folder, held, wanted) : TREEPUT_FAILED;
    return result == TREEPUT_FAILED ? treeput_lay_anew(folder, wanted) : result;
}

treeput_rc treeput_to(treeput *folder, const treerows_view *held, const treerows_view *wanted) {
    uint8_t before[TREEROWS_DIGEST_BYTES] = {0};
    uint8_t after[TREEROWS_DIGEST_BYTES] = {0};
    treeput_rc result;
    bool known;
    if (folder == NULL || folder->config.sys == NULL || !treeput_digests(held, wanted, before, after)) return TREEPUT_ARGUMENT;
    folder->report = (treeput_report){.anew = false};
    known = held != NULL && treeput_holds(folder, before);
    if (known && memcmp(before, after, sizeof before) == 0) return TREEPUT_OK;
    result = treeput_write_note(folder, treeput_in_work, after);
    if (result == TREEPUT_OK) result = treeput_change(folder, known ? held : NULL, wanted);
    return result == TREEPUT_OK ? treeput_write_note(folder, treeput_whole, after) : result;
}
